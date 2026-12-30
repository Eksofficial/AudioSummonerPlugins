#pragma once

// Pestilence: the eight creatures (no JUCE). Each is synthesized from a physical idea, nothing sampled:
//  - Creature: one full voice, for the agents nearest the listener (claws striking a surface body, a wing stroke
//    through body resonances, crackling wing membranes, stridulation, flaps and pitched-down calls, bubbles).
//  - MassGen: the statistically shaped texture for everyone else, one per kind and direction: the same events and
//    wing tones, but as streams whose rate, level and spectrum follow the agents it stands for.

#include "PestilenceCore.h"

namespace pst
{
    enum Kind { kRats = 0, kFlies, kLocusts, kBeetles, kSpiders, kBats, kMaggots, kMoths, kNumKinds };

    struct KindInfo
    {
        const char* name;
        bool crawler;
        double vCalm, vFrenzy;   // top speed in m/s, calm and in a frenzy
        double loud;             // level at 1 m (full voice and mass alike)
        double wingHz;           // wingbeat at Size 50 (0: no wings)
        double rest;             // share of time spent still when calm (landed, perched, paused)
        double vSpread;          // how much of the Spread is vertical
        const char* how;         // one line for the window and the docs
    };

    inline const KindInfo& kindInfo (int k)
    {
        static const KindInfo K[kNumKinds] =
        {
            //  name       crawl  vCalm vFrenzy loud  wingHz rest  vSpread
            { "Rats",    true,  0.5,  2.8,  1.00,   0.0, 0.30, 0.05, "Claws ticking on the surface in a trot or a gallop, fur brushing along, and squeaks as short FM chirps." },
            { "Flies",   false, 0.9,  4.0,  0.80, 190.0, 0.50, 0.45, "A wingbeat buzz near 190 Hz through the body's resonances, amplitude-modulated by the wing stroke, Doppler as they pass." },
            { "Locusts", false, 1.5,  4.5,  0.85,  19.0, 0.60, 0.35, "Wing membranes crackling on every stroke in flight; perched ones stridulate in chirps of fast pulses." },
            { "Beetles", false, 0.6,  2.4,  0.85,  85.0, 0.60, 0.30, "A low droning wingbeat and hard chitin clicks; crawling ones tap the surface with their legs." },
            { "Spiders", true,  0.2,  1.4,  1.20,   0.0, 0.70, 0.05, "Bursts of fast leg-tip contacts on the surface: a skitter, a pause, another skitter." },
            { "Bats",    false, 3.0,  7.5,  0.80,  11.0, 0.00, 0.40, "Leathery flap pulses on each downstroke and echolocation chirps pitched down into hearing, a feeding buzz when frenzied." },
            { "Maggots", true,  0.01, 0.08, 1.10,   0.0, 0.20, 0.10, "Worms and maggots: a wet writhing mass of tiny bubble and cavity pops and slow viscous squelches." },
            { "Moths",   false, 0.6,  2.0,  1.00,  28.0, 0.30, 0.50, "A soft dusty flutter of powdered wings, and taps where they batter against things." },
        };
        return K[clampv (k, 0, kNumKinds - 1)];
    }
    inline const char* const* kindNames() { static const char* const n[] = { "Rats", "Flies", "Locusts", "Beetles", "Spiders", "Bats", "Maggots", "Moths" }; return n; }

    // what a voice (or a mass stream) is told once a block
    struct Ctl
    {
        double ag = 0.3;     // agitation 0..1
        double mv = 0.0;     // speed as a share of the kind's top speed, 0..1
        double act = 1.0;    // 1 moving or flying, 0 resting (landed, perched, paused)
        double sz = 1.0;     // frequency factor from Size (2 = tiny, 0.5 = big)
        int surface = 0;
    };

    // a bubble: a sine whose pitch rises as it decays (a small bubble reaching the surface of a liquid)
    struct Bubble
    {
        double ph = 0, f = 0, fmul = 1, e = 0, k = 0;
        void start (double sr, double f0, double rise, double decayS, double amp)
        {
            ph = 0.0; f = f0; e = amp; k = std::exp (-1.0 / (decayS * sr));
            fmul = std::pow (1.0 + rise, 1.0 / (decayS * 3.0 * sr));
        }
        inline double run (double sr)
        {
            if (e < 1.0e-5) return 0.0;
            const double y = std::sin (kTau * ph) * e;
            ph += f / sr; ph -= std::floor (ph); f = std::min (f * fmul, sr * 0.4); e *= k;
            return y;
        }
    };

    // a Poisson countdown drawn for a slow rate is drawn again when the rate rises (an agitation burst answers at once)
    inline void redraw (double& t, double rate, double sr, Noise& n)
    {
        if (rate > 1.0e-6 && t > 3.0 * sr / rate + 0.05 * sr) t = n.expWait (rate) * sr;
    }

    // level trims measured offline so every kind's single voice sits near -28 dB RMS at 1 m at Agitation 35, and the
    // mass matches the voices it stands for (tests/pestilence_test.cpp prints both)
    inline double voiceTrim (int k) { static const double t[kNumKinds] = { 2.0, 0.14, 0.8, 0.042, 2.8, 0.8, 0.4, 0.6 }; return t[clampv (k, 0, kNumKinds - 1)]; }
    inline double massTrim (int k)  { static const double t[kNumKinds] = { 0.63, 1.6, 1.19, 1.66, 0.89, 0.63, 1.26, 1.24 }; return t[clampv (k, 0, kNumKinds - 1)]; }
    // winged kinds beat harder as they grow agitated
    inline double vigour (int k, double ag) { return (k == kRats || k == kSpiders || k == kMaggots) ? 1.0 : 0.55 + 0.65 * ag; }

    // harmonic recipes of the wing tones (cos t .. cos 6t)
    inline const double* wingHarm (int kind)
    {
        static const double fly[6]    = { 1.0, 0.55, 0.45, 0.32, 0.25, 0.16 };
        static const double beetle[6] = { 1.0, 0.80, 0.60, 0.45, 0.35, 0.25 };
        return kind == kBeetles ? beetle : fly;
    }

    //==================================================================================================================
    // one full voice
    struct Creature
    {
        int kind = 0; double sr = 48000.0;
        Noise n; Ctl c;
        Modes4 modes; int lastSurface = -1; double jit = 1.0, place = 1.0;
        Svf f1, f2, f3, hp1; OnePole lp1, lp2;
        Burst b1, b2, b3; Chirp ch1, ch2; Bubble bub[3]; int nextBub = 0;
        Wing wing;
        double actS = 1.0, actK = 0.001, env1 = 0.0, wob = 0.0, wobT = 0.0, wobTimer = 0.0, roll = 0.0;
        double t1 = 0, t2 = 0, t3 = 0, t4 = 0;   // countdowns in samples
        double ph = 0.0;                         // a slow wing phase (locust, bat, moth)
        int left1 = 0, left2 = 0, gaitStep = 0;
        double sqPos = 1.0, sqStep = 0.0, sqF0 = 300, sqF1 = 900, sqAmp = 0.0;
        unsigned events = 0;                     // footfalls, contacts, strokes and calls made (tests)
        unsigned contacts = 0;                   // surface contacts alone: footfalls, leg tips, wing taps (tests)

        void start (int k, std::uint32_t seed, double rate, double sizeJitter)
        {
            kind = k; sr = rate; n.seed (seed); n.rate (sr); jit = sizeJitter;
            place = n.range (0.88, 1.12);
            modes.clear(); lastSurface = -1;
            f1 = Svf(); f2 = Svf(); f3 = Svf(); hp1 = Svf(); lp1 = OnePole(); lp2 = OnePole();   // a voice may have played another kind
            b1.clear(); b2.clear(); b3.clear(); ch1.pos = ch2.pos = 1.0; for (auto& b : bub) b.e = 0.0;
            wing.phase (n.uni()); ph = n.uni();
            actS = 1.0; actK = coefFor (0.03, sr); env1 = 0.0; wob = 0.0; wobT = 0.0; wobTimer = 0.0; roll = n.uni();
            t1 = n.uni() * 0.05 * sr; t2 = n.expWait (0.5) * sr; t3 = n.expWait (1.0) * sr; t4 = n.expWait (1.0) * sr;
            left1 = left2 = 0; gaitStep = (int) (n.uni() * 4.0); sqPos = 1.0; events = 0; contacts = 0; nextBub = 0;
        }

        // once a block (kBlk samples)
        void control (const Ctl& in)
        {
            c = in;
            if (c.surface != lastSurface) { modes.set (surfaceInfo (c.surface), place, sr); lastSurface = c.surface; }
            const double sz = c.sz * jit;
            switch (kind)
            {
                case kRats:    f1.set (sr, 1800.0 * sz, 0.9); hp1.set (sr, surfaceInfo (c.surface).clickHz, 0.7); lp1.setHz (sr, 2600.0); break;
                case kFlies:
                case kBeetles:
                {
                    const bool fly = kind == kFlies;
                    // slow wobble of the wingbeat as it manoeuvres
                    wobTimer -= 32.0;
                    if (wobTimer <= 0.0) { wobT = n.range (-1.0, 1.0); wobTimer = n.range (0.15, 0.5) * sr; }
                    wob += (wobT - wob) * 0.02;
                    roll += (fly ? 7.0 : 4.0) * 32.0 / sr; roll -= std::floor (roll);
                    const double f0 = kindInfo (kind).wingHz * sz * (1.0 + 0.06 * c.ag) * (1.0 + (fly ? 0.03 : 0.02) * wob) * (0.72 + 0.28 * actS);
                    wing.setHz (f0, sr);
                    f1.set (sr, (fly ? 1150.0 : 420.0) * sz, fly ? 1.8 : 1.2);
                    f2.set (sr, (fly ? 2700.0 : 1300.0) * sz, fly ? 2.2 : 2.0);
                    hp1.set (sr, fly ? 1000.0 : 600.0, 0.7);
                    f3.set (sr, 3800.0 * std::sqrt (sz), 8.0);
                    break;
                }
                case kLocusts:  f1.set (sr, 5500.0 * std::sqrt (sz), 1.2); f2.set (sr, 7000.0 * std::pow (sz, 0.4), 3.0); lp1.setHz (sr, 700.0); hp1.set (sr, 3000.0, 0.7); break;
                case kSpiders:  hp1.set (sr, 6000.0, 0.7); f1.set (sr, 7500.0, 0.8); break;
                case kBats:     f1.set (sr, 650.0 * sz, 0.9); lp1.setHz (sr, 2200.0 * sz); f2.set (sr, 2200.0 * sz, 2.0); break;
                case kMaggots:  lp1.setHz (sr, 180.0); hp1.set (sr, 120.0, 0.7);
                                if (sqPos < 1.0) f2.set (sr, lerp (sqF0, sqF1, sqPos) * sz, 2.5);
                                break;
                case kMoths:    f1.set (sr, 1400.0 * sz, 0.7); lp1.setHz (sr, 400.0); lp2.setHz (sr, 3000.0); break;
                default: break;
            }
        }

        // a surface contact: strike the modes, plus the bare click and (on leaves) a crunch
        inline double contact (double amp, double& in)
        {
            in += amp;
            b1.kick (amp * surfaceInfo (c.surface).click, 0.0005 * sr);
            if (surfaceInfo (c.surface).crunch > 0.0) b2.kick (amp * surfaceInfo (c.surface).crunch * 0.5, 0.003 * sr);
            ++events; ++contacts;
            return amp;
        }

        // renders n samples into out (dry, at the creature, before distance and direction)
        void render (float* out, int len)
        {
            const double act = c.act, ag = c.ag, mv = c.mv, sz = c.sz * jit;
            switch (kind)
            {
                case kRats:
                {
                    const double stride = (1.5 + 7.5 * mv) * std::pow (sz, 0.35);          // strides a second
                    const bool moving = mv > 0.03 && act > 0.3;
                    static const double gait[4] = { 0.62, 0.62, 0.62, 2.14 };              // a gallop's four feet, then a gap
                    const double brushT = mv * 0.16 * act;
                    if (left1 == 0) redraw (t2, 0.06 + 1.8 * ag * ag, sr, n);
                    for (int i = 0; i < len; ++i)
                    {
                        double in = 0.0;
                        if (moving && --t1 <= 0.0)
                        {
                            contact ((0.45 + 0.55 * n.uni()) * (0.5 + 0.5 * mv), in);
                            const double g = mv > 0.45 ? gait[gaitStep & 3] : 1.0;
                            ++gaitStep;
                            t1 = sr / (4.0 * stride) * g * n.range (0.85, 1.15);
                        }
                        double y = modes.run (in) * 0.9 + hp1.hp (b1.noise (n)) * 0.5 + b2.noise (n) * 0.6;
                        env1 += (brushT - env1) * 0.0005;
                        y += f1.bp (n()) * env1 * (0.7 + 0.3 * std::sin (kTau * ph));
                        ph += 3.0 / sr; if (ph > 1.0) ph -= 1.0;
                        if (--t2 <= 0.0)
                        {
                            if (left1 > 0 || ! ch1.busy())
                            {
                                const double f0 = n.range (3500.0, 6500.0) * std::sqrt (sz);
                                ch1.start (sr, f0, f0 * n.range (0.75, 1.35), n.range (0.04, 0.15) * (1.0 - 0.3 * ag), 0.3,
                                           n.uni() < 0.5 ? 0.5 : 1.0, 0.2 + 1.8 * ag * n.uni());
                                ++events;
                                if (left1 > 0) --left1; else left1 = ag > 0.4 ? (int) (n.uni() * 3.0 * ag) : 0;
                            }
                            t2 = left1 > 0 ? n.range (0.09, 0.2) * sr : n.expWait (0.06 + 1.8 * ag * ag) * sr;
                        }
                        y += ch1.run();
                        out[i] = (float) y;
                    }
                    break;
                }
                case kFlies:
                case kBeetles:
                {
                    const bool fly = kind == kFlies;
                    const double* H = wingHarm (kind);
                    const double clickRate = fly ? 0.0 : 0.6 + 5.0 * ag;
                    const double legRate = fly ? 0.0 : (6.0 + 14.0 * mv);
                    if (! fly) { redraw (t2, clickRate, sr, n); redraw (t1, legRate, sr, n); }
                    for (int i = 0; i < len; ++i)
                    {
                        actS += (act - actS) * actK;
                        wing.tick();
                        const double h = wing.harm (H);
                        const double am = 0.82 + 0.18 * std::cos (kTau * roll);
                        double y = (0.3 * h + f1.bp (h) * 0.9 + f2.bp (h) * 0.5 + (fly ? 0.0 : 1.4 * wing.c)) * (fly ? 0.75 : 0.9);   // a beetle's big wings put weight in the fundamental
                        const double st = 0.5 + 0.5 * wing.c;
                        y += hp1.hp (n() * st * st) * (fly ? 0.22 : 0.12);    // turbulence, pulsed by each stroke
                        y *= actS * am;
                        double in = 0.0;
                        if (! fly)
                        {
                            if (--t2 <= 0.0) { b3.kick (0.5 + 0.5 * n.uni(), 0.0003 * sr); t2 = n.expWait (clickRate) * sr; ++events; }
                            const double ck = b3.noise (n);
                            y += f3.bp (ck) * 1.4;
                            if (actS < 0.5 && mv > 0.02 && --t1 <= 0.0) { contact (0.25 * (1.0 - actS), in); t1 = n.expWait (legRate) * sr; }
                            y += modes.run (in + ck * 0.3 * (1.0 - actS)) * 0.7 + b1.noise (n) * 0.3;
                        }
                        out[i] = (float) y;
                    }
                    break;
                }
                case kLocusts:
                {
                    const double fw = kindInfo (kind).wingHz * std::pow (sz, 0.4) * (1.0 + 0.1 * ag);
                    const double trainRate = 0.2 + 1.5 * ag;
                    if (left2 == 0) redraw (t2, trainRate, sr, n);
                    for (int i = 0; i < len; ++i)
                    {
                        actS += (act - actS) * actK;
                        ph += fw / sr;
                        if (ph >= 1.0) { ph -= 1.0; if (actS > 0.2) { left1 = 2 + (int) (n.uni() * 5.0); t1 = 0.0; ++events; } }
                        if (left1 > 0 && --t1 <= 0.0) { b1.kick ((0.4 + 0.6 * n.uni()) * actS, 0.00015 * sr); --left1; t1 = n.uni() * 0.003 * sr; }
                        const double cr = b1.noise (n);
                        const double sw = 0.5 - 0.5 * std::cos (kTau * ph);
                        double y = f1.bp (cr) * 1.3 + hp1.hp (cr) * 0.5 + lp1.lp (n()) * sw * sw * 0.6 * actS;
                        // stridulation when perched: trains of fast pulses (a hind leg's pegs across a wing vein)
                        if (--t2 <= 0.0)
                        {
                            if (left2 == 0 && actS < 0.6) { left2 = (int) (n.range (0.15, 0.7) * n.range (35.0, 60.0)); t3 = 0.0; ++events; }
                            t2 = left2 > 0 ? 1.0e9 : n.expWait (trainRate) * sr;
                        }
                        if (left2 > 0 && --t3 <= 0.0) { b2.kick (0.7 * (1.0 - actS), 0.0006 * sr); --left2; t3 = sr / n.range (38.0, 52.0); if (left2 == 0) t2 = n.expWait (trainRate) * sr; }
                        y += f2.bp (b2.noise (n)) * 1.6;
                        out[i] = (float) y;
                    }
                    break;
                }
                case kSpiders:
                {
                    const double rate = 8.0 * (5.0 + 9.0 * ag) * std::pow (sz, 0.3);   // eight legs
                    const bool running = act > 0.5 && mv > 0.02;
                    for (int i = 0; i < len; ++i)
                    {
                        actS += (act - actS) * actK;
                        double in = 0.0;
                        if (running && --t1 <= 0.0) { contact (0.2 + 0.35 * n.uni(), in); b3.kick (0.25, 0.00008 * sr); t1 = n.expWait (rate) * sr * 0.5 + sr / rate * 0.5; }
                        double y = modes.run (in) * 0.8 + hp1.hp (b3.noise (n) + b1.noise (n) * 0.5) * 0.6 + b2.noise (n) * 0.5;
                        y += f1.bp (n()) * 0.015 * actS;
                        out[i] = (float) y;
                    }
                    break;
                }
                case kBats:
                {
                    const double fb = kindInfo (kind).wingHz * std::pow (sz, 0.6) * (1.0 + 0.15 * ag);
                    const double callLen = n.range (0.005, 0.009) * (1.0 - 0.35 * ag);
                    const double cHi = 9000.0 * std::pow (sz, 0.3), cLo = 3800.0 * std::pow (sz, 0.3);
                    if (left1 == 0) redraw (t3, 0.3 * ag + 0.02, sr, n);
                    redraw (t4, 0.05 + 0.6 * ag * ag, sr, n);
                    for (int i = 0; i < len; ++i)
                    {
                        ph += fb / sr;
                        if (ph >= 1.0)
                        {
                            ph -= 1.0; ++events;
                            const double a = 0.8 + 0.2 * n.uni();
                            b1.kick (a, 0.012 * sr / std::sqrt (sz)); b2.kick (a, 0.002 * sr);   // the flap: a fast rise, a slower fall
                            t1 = 0.6 * sr / fb;                                                     // the membrane snaps late in the stroke
                            if (left1 == 0 && n.uni() < 0.85) t2 = 0.1 * sr / fb;                  // a search call each wingbeat
                        }
                        if (--t1 <= 0.0 && t1 > -1.5) b3.kick (0.35, 0.0005 * sr);
                        const double fl = (b1.e - b2.e) * n(); b1.env(); b2.env();
                        double y = lp1.lp (f1.bp (fl)) * 1.6 + f2.bp (b3.noise (n)) * 0.6;
                        if (t2 > 0.0 && --t2 <= 0.0) { ch1.start (sr, cHi, cLo, callLen, 0.32); ++events; }
                        // the feeding buzz: a quick run of short calls
                        if (--t3 <= 0.0)
                        {
                            if (left1 > 0) { ch1.start (sr, cHi * 0.9, cLo, 0.003, 0.28); --left1; t3 = sr / n.range (60.0, 120.0); ++events; }
                            else { if (ag > 0.5 && n.uni() < 0.5) left1 = 10 + (int) (n.uni() * 15.0); t3 = n.expWait (0.3 * ag + 0.02) * sr; }
                        }
                        if (--t4 <= 0.0)
                        {
                            const double f0 = n.range (2500.0, 4000.0) * std::pow (sz, 0.3);
                            ch2.start (sr, f0, f0 * n.range (0.8, 1.2), n.range (0.03, 0.08), 0.22, 2.0, 1.2);
                            t4 = n.expWait (0.05 + 0.6 * ag * ag) * sr;
                        }
                        y += ch1.run() + ch2.run();
                        out[i] = (float) y;
                    }
                    break;
                }
                case kMaggots:
                {
                    const double bubRate = (8.0 + 70.0 * ag) * (0.4 + 0.6 * act);
                    const double popRate = 2.0 + 15.0 * ag, sqRate = 0.8 + 4.0 * ag;
                    redraw (t1, bubRate, sr, n); redraw (t2, popRate, sr, n); redraw (t3, sqRate, sr, n);
                    for (int i = 0; i < len; ++i)
                    {
                        if (--t1 <= 0.0)
                        {
                            const double f0 = n.logRange (700.0, 3200.0) * sz, d = clampv (6.0 / std::sqrt (f0), 0.002, 0.012);
                            bub[nextBub].start (sr, f0, n.range (0.2, 0.6), d, n.range (0.12, 0.45));
                            nextBub = (nextBub + 1) % 3; ++events;
                            t1 = n.expWait (bubRate) * sr;
                        }
                        if (--t2 <= 0.0) { b1.kick (n.range (0.3, 0.8), 0.0015 * sr); f1.set (sr, n.range (400.0, 900.0) * sz, 4.0); t2 = n.expWait (popRate) * sr; }
                        if (--t3 <= 0.0 && sqPos >= 1.0)
                        {
                            sqPos = 0.0; sqStep = 1.0 / (n.range (0.08, 0.3) * sr); sqF0 = n.range (220.0, 320.0); sqF1 = n.range (500.0, 1300.0);
                            sqAmp = n.range (0.25, 0.5); t3 = n.expWait (sqRate) * sr;
                            f2.set (sr, sqF0 * sz, 2.5);
                        }
                        double y = bub[0].run (sr) + bub[1].run (sr) + bub[2].run (sr);
                        y += f1.bp (b1.noise (n)) * 1.5;
                        if (sqPos < 1.0) { y += f2.bp (n()) * sqAmp * std::sin (kPi * sqPos); sqPos += sqStep; }
                        y += hp1.hp (lp1.lp (n())) * 0.25 * (0.6 + 0.4 * std::sin (kTau * ph));
                        ph += 0.7 / sr; if (ph > 1.0) ph -= 1.0;
                        out[i] = (float) y;
                    }
                    break;
                }
                case kMoths:
                {
                    const double fm = kindInfo (kind).wingHz * std::pow (sz, 0.6) * (1.0 + 0.25 * ag);
                    const double clusterRate = 0.3 + 3.0 * ag;
                    if (left1 == 0) redraw (t2, clusterRate, sr, n);
                    for (int i = 0; i < len; ++i)
                    {
                        actS += (act - actS) * actK;
                        ph += fm / sr; if (ph >= 1.0) { ph -= 1.0; ++events; }
                        const double w = 0.5 - 0.5 * std::cos (kTau * ph), e = w * w * w * actS;
                        double y = f1.bp (n()) * e * 0.45 + lp1.lp (n()) * e * 0.5;
                        double in = 0.0;
                        if (--t2 <= 0.0)
                        {
                            if (left1 == 0) left1 = 2 + (int) (n.uni() * 7.0);
                            t2 = left1 > 0 ? sr / fm : n.expWait (clusterRate) * sr;
                        }
                        if (left1 > 0 && t2 <= 1.0)
                        {
                            contact (0.3 * (0.5 + 0.5 * n.uni()), in); --left1;
                            if (left1 == 0) t2 = n.expWait (clusterRate) * sr;
                        }
                        y += modes.run (in) * 0.6 + lp2.lp (b1.noise (n)) * 0.6;
                        out[i] = (float) y;
                    }
                    break;
                }
                default: for (int i = 0; i < len; ++i) out[i] = 0.0f; break;
            }
            const float T = (float) (voiceTrim (kind) * vigour (kind, ag));
            for (int i = 0; i < len; ++i) out[i] *= T;
        }
    };

    //==================================================================================================================
    // the mass: one stream for the agents of one kind in one direction that have no full voice
    struct MassIn
    {
        double count = 0.0;    // how many agents (weighted by presence), moving share included in act
        double act = 0.0;      // their mean activity 0..1
        double mv = 0.0;       // their mean speed share
        double gRms = 0.0;     // their typical gain (distance and presence)
        double gSum = 0.0;     // their summed power gain, sqrt: the level of incoherent tones
    };

    struct MassGen
    {
        int kind = 0; double sr = 48000.0;
        Noise n; Ctl c; MassIn m;
        Modes4 modes; int lastSurface = -1;
        Svf f1, f2, hb[3], hp1; OnePole lp1;
        Burst b1, b2, b3; Chirp call[2]; Bubble bub[4]; int nextBub = 0, nextCall = 0;
        Wing w1, w2;
        double t1 = 0, t2 = 0, t3 = 0, ph = 0, det = 0, detT = 0, detTimer = 0, sqPh = 0;
        double level = 0.0;   // smoothed, for the view

        void start (int k, std::uint32_t seed, double rate)
        {
            kind = k; sr = rate; n.seed (seed); n.rate (sr); modes.clear(); lastSurface = -1;
            f1.clear(); f2.clear(); hp1.clear(); for (auto& h : hb) h.clear(); lp1.y = 0;
            b1.clear(); b2.clear(); b3.clear(); for (auto& ch : call) ch.pos = 1.0; for (auto& b : bub) b.e = 0.0;
            w1.phase (n.uni()); w2.phase (n.uni()); t1 = t2 = t3 = 0.0; ph = n.uni(); det = detT = 0.0; detTimer = 0.0; sqPh = n.uni(); level = 0.0; nextBub = nextCall = 0; m = MassIn();
        }

        void control (const Ctl& in, const MassIn& mi)
        {
            c = in; m = mi;
            if (c.surface != lastSurface) { modes.set (surfaceInfo (c.surface), n.range (0.9, 1.1), sr); lastSurface = c.surface; }
            const double sz = c.sz;
            const double wh = kindInfo (kind).wingHz;
            if (kind == kFlies || kind == kBeetles)
            {
                detTimer -= 32.0;
                if (detTimer <= 0.0) { detT = n.range (-1.0, 1.0); detTimer = n.range (0.2, 0.6) * sr; }
                det += (detT - det) * 0.01;
                const double f0 = wh * sz * (1.0 + 0.06 * c.ag);
                w1.setHz (f0 * (1.0 + 0.035 * det), sr); w2.setHz (f0 * (1.0 - 0.045 * det + 0.02), sr);
                const bool fly = kind == kFlies;
                f1.set (sr, (fly ? 1150.0 : 420.0) * sz, fly ? 1.8 : 1.2);
                f2.set (sr, (fly ? 2700.0 : 1300.0) * sz, fly ? 2.2 : 2.0);
                for (int h = 0; h < 3; ++h) hb[h].set (sr, f0 * (h + 1), 7.0);   // a cloud of wingbeats: noise round each harmonic
                f2.set (sr, (fly ? 2700.0 : 1300.0) * sz, 2.0);
                hp1.set (sr, fly ? 1000.0 : 600.0, 0.7);
                if (! fly) lp1.setHz (sr, 6000.0);
            }
            switch (kind)
            {
                case kRats:    f1.set (sr, 1800.0 * sz, 0.9); hp1.set (sr, surfaceInfo (c.surface).clickHz, 0.7); break;
                case kLocusts: f1.set (sr, 5500.0 * std::sqrt (sz), 1.2); f2.set (sr, 7000.0 * std::pow (sz, 0.4), 3.0); lp1.setHz (sr, 700.0); break;
                case kSpiders: hp1.set (sr, 6000.0, 0.7); break;
                case kBats:    f1.set (sr, 650.0 * sz, 0.9); lp1.setHz (sr, 2200.0 * sz); break;
                case kMaggots: f1.set (sr, 600.0 * sz, 3.0); lp1.setHz (sr, 180.0); hp1.set (sr, 120.0, 0.7); f2.set (sr, (500.0 + 300.0 * std::sin (kTau * sqPh)) * sz, 2.0); sqPh += 0.4 * 32.0 / sr; break;
                case kMoths:   f1.set (sr, 1400.0 * sz, 0.7); lp1.setHz (sr, 400.0); w1.setHz (wh * std::pow (sz, 0.6) * (1.0 + 0.25 * c.ag), sr); break;
                default: break;
            }
        }

        // events per second for this stream, from its agents
        double eventRate() const
        {
            const double ag = c.ag, mv = m.mv, a = m.act, N = m.count;
            switch (kind)
            {
                case kRats:    return N * a * (mv > 0.03 ? 4.0 * (1.5 + 7.5 * mv) * std::pow (c.sz, 0.35) : 0.0);
                case kLocusts: return N * (a * kindInfo (kind).wingHz * 4.0 + (1.0 - a) * (0.2 + 1.5 * ag) * 0.4 * 45.0);
                case kBeetles: return N * (0.6 + 5.0 * ag + (1.0 - a) * (6.0 + 14.0 * mv) * 0.5);
                case kSpiders: return N * a * 8.0 * (5.0 + 9.0 * ag) * std::pow (c.sz, 0.3);
                case kBats:    return N * kindInfo (kind).wingHz * std::pow (c.sz, 0.6) * (1.0 + 0.15 * ag);
                case kMaggots: return N * (8.0 + 70.0 * ag) * (0.4 + 0.6 * a);
                case kMoths:   return N * (0.3 + 3.0 * ag) * 4.5;
                default:       return 0.0;
            }
        }

        void render (float* out, int len)
        {
            if (m.count < 1.0e-4) { for (int i = 0; i < len; ++i) out[i] = 0.0f; level *= 0.98; return; }
            const double ag = c.ag, g = m.gRms, G = m.gSum, rate = eventRate();
            const double wait = rate > 1.0e-3 ? sr / rate : 1.0e12;
            if (rate > 1.0e-3 && t1 > 4.0 * wait + 0.05 * sr) t1 = n.expWait (1.0) * wait;
            double pk = 0.0;
            switch (kind)
            {
                case kRats:
                {
                    const double brush = G * std::sqrt (std::max (0.0, m.act * m.mv)) * 0.16;
                    const double callRate = m.count * (0.06 + 1.8 * ag * ag);
                    redraw (t2, callRate, sr, n);
                    for (int i = 0; i < len; ++i)
                    {
                        double in = 0.0;
                        if ((t1 -= 1.0) <= 0.0) { const double a = g * n.range (0.3, 1.0); in += a; b1.kick (a * surfaceInfo (c.surface).click, 0.0005 * sr); if (surfaceInfo (c.surface).crunch > 0.0) b2.kick (a * surfaceInfo (c.surface).crunch * 0.5, 0.003 * sr); t1 += n.expWait (1.0) * wait; }
                        double y = modes.run (in) * 0.9 + hp1.hp (b1.noise (n)) * 0.5 + b2.noise (n) * 0.6 + f1.bp (n()) * brush;
                        if ((t2 -= 1.0) <= 0.0)
                        {
                            Chirp& ch = call[nextCall]; nextCall ^= 1;
                            if (! ch.busy()) { const double f0 = n.range (3500.0, 6500.0) * std::sqrt (c.sz); ch.start (sr, f0, f0 * n.range (0.75, 1.35), n.range (0.04, 0.15), 0.3 * g, n.uni() < 0.5 ? 0.5 : 1.0, 0.2 + 1.8 * ag * n.uni()); }
                            t2 = n.expWait (callRate) * sr;
                        }
                        y += call[0].run() + call[1].run();
                        out[i] = (float) y; pk = std::max (pk, std::abs (y));
                    }
                    break;
                }
                case kFlies:
                case kBeetles:
                {
                    const bool fly = kind == kFlies;
                    const double* H = wingHarm (kind);
                    const double tone = G * std::sqrt (std::max (0.0, m.act)) * (fly ? 0.75 : 0.9);
                    for (int i = 0; i < len; ++i)
                    {
                        w1.tick(); w2.tick();
                        const double h = (w1.harm (H) + w2.harm (H)) * 0.35;
                        const double nz = n();
                        const double cloud = hb[0].bp (nz) * 1.4 + hb[1].bp (nz) * 1.0 + hb[2].bp (nz) * 0.7;
                        const double src = h + cloud * 0.9;
                        double y = (0.3 * src + f1.bp (src) * 0.9 + f2.bp (src) * 0.5 + (fly ? 0.0 : 0.49 * (w1.c + w2.c))) * tone;
                        y += hp1.hp (n()) * tone * (fly ? 0.12 : 0.06);
                        if (! fly)
                        {
                            if ((t1 -= 1.0) <= 0.0) { b3.kick (g * n.range (0.4, 1.0), 0.0003 * sr); t1 += n.expWait (1.0) * wait; }
                            const double ck = b3.noise (n);
                            y += lp1.lp (ck) * 0.8 + modes.run (ck * 0.3 * (1.0 - m.act)) * 0.7;
                        }
                        out[i] = (float) y; pk = std::max (pk, std::abs (y));
                    }
                    break;
                }
                case kLocusts:
                {
                    const double whoosh = G * m.act * 0.25;
                    for (int i = 0; i < len; ++i)
                    {
                        if ((t1 -= 1.0) <= 0.0) { const double a = g * n.range (0.3, 1.0); if (n.uni() < m.act) b1.kick (a, 0.00015 * sr); else b2.kick (a * 0.7, 0.0006 * sr); t1 += n.expWait (1.0) * wait; }
                        const double cr = b1.noise (n);
                        double y = f1.bp (cr) * 1.3 + cr * 0.2 + f2.bp (b2.noise (n)) * 1.6 + lp1.lp (n()) * whoosh;
                        out[i] = (float) y; pk = std::max (pk, std::abs (y));
                    }
                    break;
                }
                case kSpiders:
                {
                    for (int i = 0; i < len; ++i)
                    {
                        double in = 0.0;
                        if ((t1 -= 1.0) <= 0.0) { const double a = g * n.range (0.2, 0.55); in += a; b1.kick (a * surfaceInfo (c.surface).click, 0.0005 * sr); b3.kick (a, 0.00008 * sr); if (surfaceInfo (c.surface).crunch > 0.0) b2.kick (a * surfaceInfo (c.surface).crunch * 0.5, 0.003 * sr); t1 += n.expWait (1.0) * wait; }
                        const double y = modes.run (in) * 0.8 + hp1.hp (b3.noise (n) + b1.noise (n) * 0.5) * 0.6 + b2.noise (n) * 0.5;
                        out[i] = (float) y; pk = std::max (pk, std::abs (y));
                    }
                    break;
                }
                case kBats:
                {
                    const double callRate = rate * 0.6;
                    redraw (t2, callRate, sr, n);
                    for (int i = 0; i < len; ++i)
                    {
                        if ((t1 -= 1.0) <= 0.0) { const double a = g * n.range (0.6, 1.0); b1.kick (a, 0.012 * sr / std::sqrt (c.sz)); b2.kick (a, 0.002 * sr); t1 += n.expWait (1.0) * wait; }
                        const double fl = (b1.e - b2.e) * n(); b1.env(); b2.env();
                        double y = lp1.lp (f1.bp (fl)) * 1.6;
                        if ((t2 -= 1.0) <= 0.0)
                        {
                            Chirp& ch = call[nextCall]; nextCall ^= 1;
                            if (! ch.busy()) { const double s3 = std::pow (c.sz, 0.3) * n.range (0.92, 1.08); ch.start (sr, 9000.0 * s3, 3800.0 * s3, n.range (0.004, 0.009) * (1.0 - 0.35 * ag), 0.32 * g); }
                            t2 = n.expWait (callRate) * sr;
                        }
                        y += call[0].run() + call[1].run();
                        out[i] = (float) y; pk = std::max (pk, std::abs (y));
                    }
                    break;
                }
                case kMaggots:
                {
                    const double bed = G * 0.25, popWait = sr / std::max (1.0e-3, m.count * (2.0 + 15.0 * ag)), sq = G * (0.15 + 0.2 * ag);
                    if (t2 > 4.0 * popWait + 0.05 * sr) t2 = n.expWait (1.0) * popWait;
                    for (int i = 0; i < len; ++i)
                    {
                        if ((t1 -= 1.0) <= 0.0)
                        {
                            const double f0 = n.logRange (700.0, 3200.0) * c.sz, d = clampv (6.0 / std::sqrt (f0), 0.002, 0.012);
                            bub[nextBub].start (sr, f0, n.range (0.2, 0.6), d, g * n.range (0.12, 0.45)); nextBub = (nextBub + 1) & 3;
                            t1 += n.expWait (1.0) * wait;
                        }
                        if ((t2 -= 1.0) <= 0.0) { b1.kick (g * n.range (0.3, 0.8), 0.0015 * sr); t2 += n.expWait (1.0) * popWait; }
                        double y = bub[0].run (sr) + bub[1].run (sr) + bub[2].run (sr) + bub[3].run (sr);
                        const double nz = n();
                        y += f1.bp (b1.noise (n)) * 1.5 + f2.bp (nz) * sq + hp1.hp (lp1.lp (nz)) * bed;
                        out[i] = (float) y; pk = std::max (pk, std::abs (y));
                    }
                    break;
                }
                case kMoths:
                {
                    const double fl = G * std::sqrt (std::max (0.0, m.act));
                    for (int i = 0; i < len; ++i)
                    {
                        w1.tick();
                        const double w = 0.5 - 0.5 * w1.c, e = 0.35 + 0.65 * w * w;   // many wings: the stroke shows only a little
                        double y = (f1.bp (n()) * 0.45 + lp1.lp (n()) * 0.5) * e * fl * 0.6;
                        double in = 0.0;
                        if ((t1 -= 1.0) <= 0.0) { in += g * 0.3 * n.range (0.5, 1.0); b1.kick (in * 0.5, 0.0003 * sr); t1 += n.expWait (1.0) * wait; }
                        y += modes.run (in) * 0.6 + b1.noise (n) * 0.4;
                        out[i] = (float) y; pk = std::max (pk, std::abs (y));
                    }
                    break;
                }
                default: for (int i = 0; i < len; ++i) out[i] = 0.0f; break;
            }
            if (t1 < -1.0e6) t1 = 0.0;
            const double T = voiceTrim (kind) * massTrim (kind) * vigour (kind, ag);
            for (int i = 0; i < len; ++i) out[i] = (float) (out[i] * T);
            level = std::max (pk * T, level * 0.98);
        }
    };
}
