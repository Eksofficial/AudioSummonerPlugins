#pragma once

// Conflagration control modules: Tide (LFO), Hound (follower), Bones (random and chaos), Relics (macros).
// Control signals are -1..1 (a Filter's Cutoff CV of 1 opens it two octaves); gates are 0 or 1.
// Reuses: the LFO shapes of the Summoner Link (SkLink.h evalPeriodic), sk::Env, sk::Yin (Cataclysm / Masquerade's pitch tracker),
// sk::Drift, sk::Rng.

#include "ConflagrationGraph.h"
#include "SkLink.h"

namespace cfl
{
    // Tide: an LFO that wanders, wanes and can follow the moon (the host's bar).
    class TideModule : public Module
    {
    public:
        const char* type() const override { return "tide"; }
        const char* title() const override { return "Tide"; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Control }, { "phase", "Phase", Sig::Control } }; }
        std::vector<ParamDef> params() const override
        {
            return { { "rate", "Rate", 0.4f }, { "shape", "Shape", 0.0f }, { "depth", "Depth", 0.8f },
                     { "wander", "Wander", 0.0f }, { "wane", "Wane", 0.0f }, { "moon", "Moon", 0.25f, kOffOn, 2 } };
        }
        void prepare (double s) override { Module::prepare (s); drift.set (s, 3.0); reset(); }
        void reset() override { rng.seed (4242u); drift.v = drift.target = 0.5; drift.timer = 0.0; phase = 0.0; age = 0.0; wasPlaying = false; }

        static double rateHz (double v) { return 0.02 * std::pow (1000.0, v); }      // 0.02 .. 20 Hz
        std::string valueText (int k, float v) const override { return k == 0 && param (5) < 0.5f ? hzText (rateHz (v)) : std::string(); }
        static double barsFor (double v) { static const double b[6] = { 8, 4, 2, 1, 0.5, 0.25 }; return b[std::clamp ((int) (v * 6.0), 0, 5)]; }

        void process (const Context& c, const Val*, Val* out) override
        {
            if (c.playing && ! wasPlaying) age = 0.0;               // the wane starts again with the song
            wasPlaying = c.playing;
            const bool moon = param (5) > 0.5f && c.playing;
            double ph;
            if (moon) ph = c.ppq / (4.0 * barsFor (param (0)));
            else
            {
                const double w = param (3), wob = (drift.process (rng) - 0.5) * 2.0;     // -1..1, slow
                phase += rateHz (param (0)) * std::pow (2.0, wob * w * 2.0) / sr;
                ph = phase;
            }
            ph -= std::floor (ph);
            // Shape morphs through sine, triangle, saw, square, smooth random, stepped random
            static const int shapes[6] = { sk::link::shSine, sk::link::shTriangle, sk::link::shSawUp, sk::link::shSquare, sk::link::shSmoothRandom, sk::link::shSteppedRandom };
            const double pos = param (1) * 5.0;
            const int i0 = std::clamp ((int) pos, 0, 4);
            const double fr = pos - i0;
            sk::link::Periodic d {}; d.kind = 1; d.bipolar = 1; d.seed = 7u;
            d.shape = shapes[i0]; const double a = sk::link::evalPeriodic (d, ph + (moon ? std::floor (c.ppq / (4.0 * barsFor (param (0)))) : std::floor (phase)));
            d.shape = shapes[i0 + 1]; const double b = sk::link::evalPeriodic (d, ph + (moon ? std::floor (c.ppq / (4.0 * barsFor (param (0)))) : std::floor (phase)));
            double v = a + (b - a) * fr;
            age += 1.0 / sr;
            const double w = param (4);
            const double wane = w < 0.02 ? 1.0 : std::exp (-age / (2.0 * std::pow (30.0, 1.0 - w)));
            out[0] = { v * param (2) * wane, 0.0 };
            out[1] = { ph * 2.0 - 1.0, 0.0 };
        }
    private:
        double phase = 0.0, age = 0.0; bool wasPlaying = false;
        sk::Drift drift; sk::Rng rng;
    };

    // Hound: follows the loudness (Level), bites at every hit (Bite, a gate) and howls the pitch (Howl).
    class HoundModule : public Module
    {
    public:
        const char* type() const override { return "hound"; }
        const char* title() const override { return "Hound"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "level", "Level", Sig::Control }, { "bite", "Bite", Sig::Gate }, { "howl", "Howl", Sig::Control } }; }
        std::vector<ParamDef> params() const override { return { { "attack", "Attack", 0.2f }, { "release", "Release", 0.4f }, { "gain", "Gain", 0.5f }, { "scent", "Scent", 0.5f }, { "depth", "Depth", 1.0f } }; }
        void prepare (double s) override { Module::prepare (s); yin.prepare (s); reset(); }
        void reset() override { env.v = fast.v = slow.v = 0.0; yin.reset(); biteHold = 0; refractory = 0; howl = 0.0; }
        void process (const Context&, const Val* in, Val* out) override
        {
            const double x = 0.5 * (in[0].l + in[0].r);
            env.set (sr, 0.001 + 0.1 * param (0) * param (0), 0.01 + 1.0 * param (1) * param (1));
            const double e = env.process (x);
            const double gain = 0.5 * std::pow (16.0, param (2));                        // 0.5 .. 8
            fast.set (sr, 0.0005, 0.02); slow.set (sr, 0.03, 0.25);
            const double f = fast.process (x), sl = slow.process (x);
            const double ratio = 4.0 - 3.0 * param (3);
            if (refractory > 0) --refractory;
            if (refractory == 0 && f > 0.02 && f > sl * ratio) { biteHold = (int) (0.04 * sr); refractory = (int) (0.06 * sr); }
            const bool bite = biteHold > 0; if (biteHold > 0) --biteHold;
            yin.push (x);
            if (yin.voiced && yin.f0 > 40.0)
            {
                const double t = std::clamp (std::log2 (yin.f0 / 55.0) / 4.0, 0.0, 1.0);   // 55 Hz .. 880 Hz
                howl += (t - howl) * 0.001;
            }
            out[0] = { std::min (1.0, e * gain) * param (4), 0.0 };
            out[1] = { bite ? 1.0 : 0.0, 0.0 };
            out[2] = { (howl * 2.0 - 1.0) * param (4), 0.0 };
        }
    private:
        sk::Env env, fast, slow; sk::Yin yin;
        int biteHold = 0, refractory = 0; double howl = 0.0;
    };

    // Bones: dice with a mood (Luck), and the Lorenz butterfly as three moving values.
    class BonesModule : public Module
    {
    public:
        const char* type() const override { return "bones"; }
        const char* title() const override { return "Bones"; }
        std::vector<PortDef> ins() const override { return { { "clock", "Clock", Sig::Clock } }; }
        std::vector<PortDef> outs() const override { return { { "dice", "Dice", Sig::Control }, { "x", "X", Sig::Control }, { "y", "Y", Sig::Control }, { "z", "Z", Sig::Control } }; }
        std::vector<ParamDef> params() const override { return { { "rate", "Rate", 0.4f }, { "smooth", "Smooth", 0.3f }, { "luck", "Luck", 0.0f }, { "chaos", "Chaos", 0.4f }, { "seed", "Seed", 0.0f }, { "depth", "Depth", 1.0f } }; }
        void prepare (double s) override { Module::prepare (s); reset(); }
        void reset() override
        {
            const unsigned seed = (unsigned) (param (4) * 999.0f) + 1u;
            rng.seed (seed * 2246822519u); timer = 0.0; since = 0; prev = target = cur = rng.bip();
            lx = 1.0 + 0.01 * (double) (seed % 97); ly = 1.0; lz = 1.0; lastSeed = seed;
            for (int i = 0; i < 2000; ++i) stepLorenz (0.005);                    // settle onto the butterfly
        }
        void process (const Context&, const Val* in, Val* out) override
        {
            if ((unsigned) (param (4) * 999.0f) + 1u != lastSeed) reset();
            const bool useClock = connected (0);
            bool tick = false;
            if (useClock) { tick = in[0].l > 0.5 && ! clockHigh; clockHigh = in[0].l > 0.5; }
            else { timer += 0.5 * std::pow (60.0, param (0)) / sr; if (timer >= 1.0) { timer -= 1.0; tick = true; } }   // 0.5 .. 30 steps a second
            ++since;
            if (tick)
            {
                lastInterval = std::max (1, since); since = 0;
                prev = cur; 
                const double last = target;
                if (rng.uni() < param (2)) target = std::clamp (last + rng.bip() * 0.25, -1.0, 1.0);   // Luck: a small step, it keeps its mood
                else target = rng.bip();                                                                // or a fresh throw
            }
            const double glide = std::min (1.0, (double) since / (param (1) * (double) lastInterval + 1.0));
            cur = prev + (target - prev) * (0.5 - 0.5 * std::cos (3.14159265358979 * glide));
            stepLorenz ((0.05 + 4.0 * param (3) * param (3)) / sr);                                    // Chaos: about 0.05 to 4 wing loops a second
            out[0] = { cur * param (5), 0.0 };
            out[1] = { std::clamp (lx / 20.0, -1.0, 1.0) * param (5), 0.0 };
            out[2] = { std::clamp (ly / 28.0, -1.0, 1.0) * param (5), 0.0 };
            out[3] = { std::clamp ((lz - 25.0) / 25.0, -1.0, 1.0) * param (5), 0.0 };
        }
    private:
        void stepLorenz (double dt)                                               // one RK4 step of the Lorenz system (sigma 10, rho 28, beta 8/3)
        {
            auto f = [] (double x, double y, double z, double& a, double& b, double& c) { a = 10.0 * (y - x); b = x * (28.0 - z) - y; c = x * y - (8.0 / 3.0) * z; };
            double k1x, k1y, k1z, k2x, k2y, k2z, k3x, k3y, k3z, k4x, k4y, k4z;
            f (lx, ly, lz, k1x, k1y, k1z);
            f (lx + 0.5 * dt * k1x, ly + 0.5 * dt * k1y, lz + 0.5 * dt * k1z, k2x, k2y, k2z);
            f (lx + 0.5 * dt * k2x, ly + 0.5 * dt * k2y, lz + 0.5 * dt * k2z, k3x, k3y, k3z);
            f (lx + dt * k3x, ly + dt * k3y, lz + dt * k3z, k4x, k4y, k4z);
            lx += dt / 6.0 * (k1x + 2 * k2x + 2 * k3x + k4x); ly += dt / 6.0 * (k1y + 2 * k2y + 2 * k3y + k4y); lz += dt / 6.0 * (k1z + 2 * k2z + 2 * k3z + k4z);
        }
        sk::Rng rng; double timer = 0.0, prev = 0.0, target = 0.0, cur = 0.0, lx = 1, ly = 1, lz = 1; int since = 0, lastInterval = 24000; bool clockHigh = false; unsigned lastSeed = 0;
    };

    // Relics: six named macros and two buttons, Light and Snuff, that give gates while held.
    class RelicsModule : public Module
    {
    public:
        const char* type() const override { return "relics"; }
        const char* title() const override { return "Relics"; }
        std::vector<PortDef> outs() const override
        {
            return { { "m1", "I", Sig::Control }, { "m2", "II", Sig::Control }, { "m3", "III", Sig::Control }, { "m4", "IV", Sig::Control },
                     { "m5", "V", Sig::Control }, { "m6", "VI", Sig::Control }, { "light", "Light", Sig::Gate }, { "snuff", "Snuff", Sig::Gate } };
        }
        std::vector<ParamDef> params() const override
        {
            return { { "m1", "I", 0.5f }, { "m2", "II", 0.5f }, { "m3", "III", 0.5f }, { "m4", "IV", 0.5f }, { "m5", "V", 0.5f }, { "m6", "VI", 0.5f },
                     { "light", "Light", 0.25f, kOffOn, 2 }, { "snuff", "Snuff", 0.25f, kOffOn, 2 } };
        }
        void process (const Context&, const Val*, Val* out) override
        {
            for (int i = 0; i < 6; ++i)
            {
                const double t = param (i) * 2.0 - 1.0;
                sm[i] += (t - sm[i]) * 0.01;                                     // about 2 ms: no zipper noise on a turned knob
                out[i] = { sm[i], 0.0 };
            }
            out[6] = { param (6) > 0.5f ? 1.0 : 0.0, 0.0 };
            out[7] = { param (7) > 0.5f ? 1.0 : 0.0, 0.0 };
        }
        void reset() override { for (auto& x : sm) x = 0.0; }
    private:
        double sm[6] {};
    };
}
