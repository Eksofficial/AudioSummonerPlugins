#pragma once

// Conflagration space modules, each after a Make Noise module and simplified:
//   Labyrinth (Plexiphon)  a stereo "spatial texturizer": eight delay lines whose feedback tangles from separate echoes into one reverb.
//   Mimic     (Mimeophon)  a stereo repeater in four zones (a Karplus ring to a ten second loop), skew, halo, colour, reverse, infinite repeats.
//   Canticle  (Echophon)   an echo with a pitch shifter in its feedback (two octaves either way), a saturating loop, freeze, tempo sync.
//   Crypt     (Erbe-Verb)  a modeless reverb: size, decay to infinite, pre-delay, absorption, modulation, tilt and a reversed tail.
// They share the kit's delay lines; none of this is Make Noise's code, it is built from their descriptions.

#include "ConflagrationGraph.h"

namespace cfl
{
    namespace space
    {
        // a clock's period, measured from its ticks (0 until two have come)
        struct ClockPeriod
        {
            double since = 0.0, period = 0.0; bool prev = false;
            void reset() { since = period = 0.0; prev = false; }
            void tick (double v)
            {
                since += 1.0;
                const bool hi = v > 0.5;
                if (hi && ! prev) { if (since > 4.0 && since < 24.0 * 48000.0) period = since; since = 0.0; }
                prev = hi;
            }
        };
        // 1/4 .. 4 of the clock, chosen by a dial
        inline double syncRatio (double v)
        {
            static const double r[9] = { 0.25, 1.0 / 3.0, 0.5, 2.0 / 3.0, 1.0, 1.5, 2.0, 3.0, 4.0 };
            return r[std::clamp ((int) (v * 9.0), 0, 8)];
        }
        // plays the last `win` samples of a ring backwards: two Hann-windowed heads half a window apart
        struct Backwards
        {
            double ph = 0.0;
            inline double process (const sk::Ring& r, double win)
            {
                win = std::max (win, 64.0);
                ph += 2.0 / win; if (ph >= 1.0) ph -= 1.0;
                double p2 = ph + 0.5; if (p2 >= 1.0) p2 -= 1.0;
                return r.read (std::max (2.0, ph * win)) * sk::hann01 (ph) + r.read (std::max (2.0, p2 * win)) * sk::hann01 (p2);
            }
        };
    }

    //==========================================================================
    class LabyrinthModule : public Module
    {
    public:
        const char* type() const override { return "labyrinth"; }
        const char* title() const override { return "Labyrinth"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override
        {
            return { { "plexus", "Plexus", 0.55f }, { "size", "Size", 0.45f }, { "decay", "Decay", 0.6f }, { "diffuse", "Diffuse", 0.5f }, { "color", "Color", 0.5f }, { "couple", "Couple", 0.6f }, { "mix", "Mix", 0.4f } };
        }
        void prepare (double s) override
        {
            Module::prepare (s);
            for (int i = 0; i < N; ++i) { ring[i].init ((int) (2.7 * s)); ap[i][0].init ((int) ((0.0023 + 0.0004 * i) * s)); ap[i][1].init ((int) ((0.0041 + 0.0007 * i) * s)); }
            reset();
        }
        void reset() override
        {
            for (int i = 0; i < N; ++i) { ring[i].clear(); ap[i][0].clear(); ap[i][1].clear(); lp[i] = hp[i] = 0.0; dCur[i] = -1.0; }
            tick = 0;
        }
        void process (const Context&, const Val* in, Val* out) override
        {
            static const double ratio[N] = { 1.0, 1.27, 1.61, 1.93, 2.37, 2.81, 3.29, 3.83 };
            if ((tick++ & 31) == 0)
            {
                const int idx = std::clamp ((int) (param (0) * 3.99), 0, 3); n = 1 << idx;                       // 1, 2, 4 or 8 paths
                ent = param (0);
                base = 0.006 * std::pow (100.0, param (1));                                                      // 6 ms .. 0.6 s
                const double rt60 = param (2) > 0.98 ? 1.0e6 : 0.3 * std::pow (100.0, param (2));               // 0.3 s .. 30 s, then forever
                const double col = param (4);
                lpC = sk::lpCoef (col < 0.5 ? 800.0 * std::pow (20.0, col * 2.0) : 16000.0, sr);
                hpC = col > 0.5 ? sk::lpCoef (60.0 * std::pow (25.0, (col - 0.5) * 2.0), sr) : 0.0;
                for (int i = 0; i < N; ++i)
                {
                    const double dsec = base * ratio[i];
                    target[i] = std::clamp (dsec * sr, 4.0, (double) ring[i].size - 8.0);
                    gain[i] = rt60 > 1.0e5 ? 0.9995 : std::pow (10.0, -3.0 * dsec / rt60);
                }
                apG = 0.7 * param (3);
            }
            double y[N], mixed[N];
            for (int i = 0; i < N; ++i)
            {
                if (dCur[i] < 0.0) dCur[i] = target[i];
                dCur[i] += (target[i] - dCur[i]) * 0.0005;
                double v = i < n ? ring[i].read (dCur[i]) * fresh (dCur[i]) : 0.0;
                lp[i] = lpC * lp[i] + (1.0 - lpC) * v; v = lp[i];
                if (hpC > 0.0) { hp[i] = hpC * hp[i] + (1.0 - hpC) * v; v -= hp[i]; }
                y[i] = v * gain[i];
            }
            double h[N]; for (int i = 0; i < N; ++i) h[i] = y[i];                          // the entangled part: a Hadamard mix of the lines
            for (int len = 1; len < N; len <<= 1) for (int i = 0; i < N; i += len << 1) for (int j = i; j < i + len; ++j) { const double a = h[j], b = h[j + len]; h[j] = a + b; h[j + len] = a - b; }
            const double hs = 1.0 / std::sqrt ((double) N) * std::sqrt ((double) N / (double) n);
            for (int i = 0; i < N; ++i) mixed[i] = (1.0 - ent) * y[(i + n - 1) % n] + ent * h[i] * hs;   // the separate part: each path feeds the next
            const double c = param (5) * 0.5;
            const double inL = in[0].l * (1.0 - c) + in[0].r * c, inR = in[0].r * (1.0 - c) + in[0].l * c;
            double wl = 0, wr = 0;
            for (int i = 0; i < n; ++i)
            {
                double x = (i & 1) ? inR : inL;
                x = ap[i][1].process (ap[i][0].process (x * 0.5, apG), apG);
                ring[i].push (x + mixed[i]);
                if (i & 1) wr += y[i]; else wl += y[i];
            }
            for (int i = n; i < N; ++i) ring[i].push (0.0);
            const double norm = 1.6 / std::sqrt (std::max (1.0, (double) n * 0.5)), m = param (6);
            const double oL = (wl * (1.0 - c) + wr * c) * norm, oR = (wr * (1.0 - c) + wl * c) * norm;
            out[0] = { in[0].l * (1.0 - m * 0.5) + oL * m, in[0].r * (1.0 - m * 0.5) + oR * m };
        }
    private:
        static constexpr int N = 8;
        sk::Ring ring[N]; sk::Allpass ap[N][2]; double lp[N] {}, hp[N] {}, dCur[N] {}, target[N] {}, gain[N] {}, lpC = 0.0, hpC = 0.0, apG = 0.35, base = 0.05, ent = 0.5; int n = 4, tick = 0;
    };

    //==========================================================================
    class MimicModule : public Module
    {
    public:
        const char* type() const override { return "mimic"; }
        const char* title() const override { return "Mimic"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio }, { "clock", "Clock", Sig::Clock } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        static inline const char* const kZones[4] = { "A", "B", "C", "D" };
        static inline const char* const kFlip[2] = { "Fwd", "Back" };
        std::vector<ParamDef> params() const override
        {
            return { { "zone", "Zone", stepValue (2, 4), kZones, 4 }, { "rate", "Rate", 0.5f }, { "skew", "Skew", 0.5f }, { "repeats", "Repeats", 0.45f }, { "halo", "Halo", 0.0f },
                     { "color", "Color", 0.5f }, { "flip", "Flip", 0.25f, kFlip, 2 }, { "mix", "Mix", 0.5f } };
        }
        void prepare (double s) override
        {
            Module::prepare (s); ringL.init ((int) (10.6 * s)); ringR.init ((int) (10.6 * s));
            apL[0].init ((int) (0.0131 * s)); apL[1].init ((int) (0.0229 * s)); apR[0].init ((int) (0.0149 * s)); apR[1].init ((int) (0.0257 * s)); reset();
        }
        void reset() override
        {
            ringL.clear(); ringR.clear(); for (auto& a : apL) a.clear(); for (auto& a : apR) a.clear();
            dL = dR = -1.0; lpL = lpR = hpL = hpR = 0.0; bl = space::Backwards {}; br = space::Backwards {}; br.ph = 0.25; clk.reset();
        }
        void process (const Context&, const Val* in, Val* out) override
        {
            clk.tick (in[1].l);
            static const double lo[4] = { 0.0004, 0.01, 0.1, 1.0 }, hi[4] = { 0.01, 0.1, 1.0, 10.0 };
            const int z = stepOf (param (0), 4);
            const bool sync = connected (1) && clk.period > 0.0;
            double t = sync ? clk.period / sr * space::syncRatio (param (1)) : lo[z] * std::pow (hi[z] / lo[z], param (1));
            t = std::clamp (t, 0.0004, 10.4);
            const double sk2 = param (2) * 2.0 - 1.0;                                    // Skew: the right side runs at a different rate from the left
            const double tL = t * std::pow (2.0, -sk2), tR = t * std::pow (2.0, sk2);
            const double tgL = std::clamp (tL * sr, 2.0, (double) ringL.size - 8.0), tgR = std::clamp (tR * sr, 2.0, (double) ringL.size - 8.0);
            if (dL < 0.0) { dL = tgL; dR = tgR; }
            const double glide = sync ? 0.01 : 0.0004;                                   // a rate change bends the pitch, as tape does; synced time jumps cleanly
            dL += (tgL - dL) * glide; dR += (tgR - dR) * glide;
            const bool back = stepOf (param (6), 2) == 1;
            const double tapL = (back ? bl.process (ringL, dL) : ringL.read (dL)) * fresh (dL), tapR = (back ? br.process (ringR, dR) : ringR.read (dR)) * fresh (dR);
            const double v = param (3), fb = v >= 0.97 ? 1.04 : v / 0.97;               // up to and beyond infinite
            const double halo = param (4), col = param (5);
            double fl = tapL * (1.0 - 0.5 * halo) + tapR * 0.5 * halo, fr = tapR * (1.0 - 0.5 * halo) + tapL * 0.5 * halo;
            if (halo > 0.01) { const double g = 0.55 * halo; fl = apL[1].process (apL[0].process (fl, g), g); fr = apR[1].process (apR[0].process (fr, g), g); }
            const double lpc = sk::lpCoef (col < 0.5 ? 700.0 * std::pow (28.0, col * 2.0) : 19000.0, sr), hpc = col > 0.5 ? sk::lpCoef (40.0 * std::pow (60.0, (col - 0.5) * 2.0), sr) : 0.0;
            lpL = lpc * lpL + (1.0 - lpc) * fl; lpR = lpc * lpR + (1.0 - lpc) * fr; fl = lpL; fr = lpR;
            if (hpc > 0.0) { hpL = hpc * hpL + (1.0 - hpc) * fl; hpR = hpc * hpR + (1.0 - hpc) * fr; fl -= hpL; fr -= hpR; }
            ringL.push (in[0].l + std::tanh (fl * fb)); ringR.push (in[0].r + std::tanh (fr * fb));
            const double m = param (7);
            out[0] = { in[0].l * (1.0 - m * 0.5) + tapL * m, in[0].r * (1.0 - m * 0.5) + tapR * m };
        }
    private:
        sk::Ring ringL, ringR; sk::Allpass apL[2], apR[2]; space::Backwards bl, br; space::ClockPeriod clk; double dL = -1.0, dR = -1.0, lpL = 0, lpR = 0, hpL = 0, hpR = 0;
    };

    //==========================================================================
    class CanticleModule : public Module
    {
    public:
        const char* type() const override { return "canticle"; }
        const char* title() const override { return "Canticle"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio }, { "clock", "Clock", Sig::Clock }, { "pitch", "Pitch CV", Sig::Control } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        static inline const char* const kFreeze[2] = { "Off", "On" };
        std::vector<ParamDef> params() const override
        {
            return { { "time", "Time", 0.5f }, { "fb", "Feedback", 0.45f }, { "pitch", "Pitch", 0.5f }, { "mix", "Mix", 0.4f }, { "freeze", "Freeze", 0.25f, kFreeze, 2 },
                     { "sat", "Saturate", 0.3f }, { "tone", "Tone", 0.7f } };
        }
        void prepare (double s) override { Module::prepare (s); ringL.init ((int) (2.0 * s)); ringR.init ((int) (2.0 * s)); reset(); }
        void reset() override { ringL.clear(); ringR.clear(); shL = sk::Shifter {}; shR = sk::Shifter {}; d = -1.0; lpL = lpR = 0.0; mixS = -1.0; clk.reset(); }
        void process (const Context&, const Val* in, Val* out) override
        {
            clk.tick (in[1].l);
            const bool sync = connected (1) && clk.period > 0.0;
            double t = sync ? clk.period / sr * space::syncRatio (param (0)) : 0.007 * std::pow (243.0, param (0));        // 7 ms .. 1.7 s
            const double tg = std::clamp (t * sr, 16.0, 1.7 * sr);
            if (d < 0.0) d = tg;
            d += (tg - d) * (sync ? 0.01 : 0.0006);
            const double semis = std::clamp ((param (2) * 2.0 - 1.0) * 24.0 + in[2].l * 12.0, -24.0, 24.0), ratio = std::pow (2.0, semis / 12.0);
            const bool freeze = stepOf (param (4), 2) == 1;
            double tapL, tapR;
            if (std::abs (semis) < 0.02) { tapL = ringL.read (d); tapR = ringR.read (d); }
            else
            {
                const double win = std::min (0.05 * sr, d * 1.6), baseD = std::max (2.0, d - win * 0.5);
                shL.setWindow (win); shR.setWindow (win); shL.setRatio (ratio); shR.setRatio (ratio);
                tapL = shL.process (ringL, baseD); tapR = shR.process (ringR, baseD);
            }
            if (! freeze) { const double kept = fresh (d); tapL *= kept; tapR *= kept; }        // (a frozen loop is held on purpose)
            const double fb = freeze ? 1.0 : param (1) * 1.05, sat = 1.0 + param (5) * 4.0;
            const double lpc = sk::lpCoef (1000.0 * std::pow (18.0, param (6)), sr);
            lpL = lpc * lpL + (1.0 - lpc) * tapL; lpR = lpc * lpR + (1.0 - lpc) * tapR;
            const double gIn = freeze ? 0.0 : 1.0;
            ringL.push (in[0].l * gIn + std::tanh (lpL * fb * sat) / sat * (sat > 1.0 ? 1.0 + (sat - 1.0) * 0.25 : 1.0));
            ringR.push (in[0].r * gIn + std::tanh (lpR * fb * sat) / sat * (sat > 1.0 ? 1.0 + (sat - 1.0) * 0.25 : 1.0));
            if (mixS < 0.0) mixS = param (3);
            mixS += (param (3) - mixS) * 0.003;                                         // a vactrol's lag on the mix
            out[0] = { in[0].l * (1.0 - mixS * 0.5) + tapL * mixS, in[0].r * (1.0 - mixS * 0.5) + tapR * mixS };
        }
    private:
        sk::Ring ringL, ringR; sk::Shifter shL, shR; space::ClockPeriod clk; double d = -1.0, lpL = 0, lpR = 0, mixS = -1.0;
    };

    //==========================================================================
    class CryptModule : public Module
    {
    public:
        const char* type() const override { return "crypt"; }
        const char* title() const override { return "Crypt"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override
        {
            return { { "size", "Size", 0.5f }, { "decay", "Decay", 0.55f }, { "pre", "Pre", 0.1f }, { "rev", "Reverse", 0.0f }, { "absorb", "Absorb", 0.4f },
                     { "mod", "Modulate", 0.25f }, { "tilt", "Tilt", 0.5f }, { "mix", "Mix", 0.4f } };
        }
        void prepare (double s) override
        {
            Module::prepare (s); fdn.prepare (s, 4.0, 90210u); pre.init ((int) (0.55 * s)); wet.init ((int) (3.0 * s)); reset();
        }
        void reset() override { fdn.restart(); pre.clear(); wet.clear(); back = space::Backwards {}; lo.reset(); hi.reset(); loR.reset(); hiR.reset(); lastKey = -1.0; tick = 0; }
        void process (const Context&, const Val* in, Val* out) override
        {
            if ((tick++ & 31) == 0)
            {
                const double key = param (0) + param (1) * 3.0 + param (4) * 7.0 + param (5) * 13.0 + param (6) * 31.0;
                if (key != lastKey)
                {
                    lastKey = key;
                    const double rt60 = param (1) > 0.98 ? 1.0e5 : 0.3 * std::pow (200.0, param (1));                // 0.3 s .. 60 s, then forever
                    fdn.set (0.2 + param (0) * 3.4, rt60, 16000.0 * std::pow (0.05, param (4)), param (5) * 4.0);       // coffin .. heavens; absorption; the line wobble
                    const double t = (param (6) - 0.5) * 2.0;
                    lo.lowShelf (sr, 600.0, -t * 9.0); hi.highShelf (sr, 1800.0, t * 9.0); loR = lo; hiR = hi; loR.reset(); hiR.reset();
                }
            }
            const double mono = 0.5 * (in[0].l + in[0].r);
            const double pd = std::clamp (0.007 * std::pow (71.4, param (2)) * sr, 2.0, 0.5 * sr);
            pre.push (mono);
            double l, r; fdn.process (pre.read (pd), l, r);
            if (const double k = oldTail(); k < 1.0) { l *= k; r *= k; }
            l = hi.process (lo.process (l)); r = hiR.process (loR.process (r));                 // the tilt, on each side
            wet.push (0.5 * (l + r));
            const double rv = param (3);
            double ol = l, orr = r;
            if (rv > 0.01)
            {
                const double w = (0.4 + param (0) * 0.9) * sr, back1 = back.process (wet, w) * fresh (w);
                ol = l * (1.0 - rv) + back1 * rv * 1.2; orr = r * (1.0 - rv) + back1 * rv * 1.2;
            }
            const double m = param (7);
            out[0] = { in[0].l * (1.0 - m * 0.6) + ol * m * 1.4, in[0].r * (1.0 - m * 0.6) + orr * m * 1.4 };
        }
    protected:
        void clearTail() override { fdn.reset(); }
    private:
        sk::Fdn8 fdn; sk::Ring pre, wet; space::Backwards back; sk::Biquad lo, hi, loR, hiR; double lastKey = -1.0; int tick = 0;
    };
}
