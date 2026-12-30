#pragma once

// Sanctum 0.4: the fourteen cards that join the first eight (retired/Sanctum/SANCTUM.md, "Modules"). Same rules as SanctumModules.h:
// plain C++, one frame of up to 8 channels in place, prepare / set / process / reset, meters, an IN key that crossfades
// over 20 ms, and the analog engine (Analog: parts born off their markings, 1/f drift, the rail's sag). Each one also
// has a twist of its own, a job no ordinary 500-series card does, so no two behave alike:
//  Vigil      gate          DARKEN: as it closes the sound goes dark and far as well as down, like a door on a room
//  Seal       limiter       WAX: a soft knee and an opto's slow second release, warming what it holds
//  Strike     transients    ANVIL: every hit rings a small struck bell, tuned (Tune)
//  Choir      chorus        up to four voices that breathe on their own; AGE: a bucket-brigade's dark grit
//  Echoes     tape delay    WEAR (wow, flutter, a saturating loop) and SCATTER (extra heads that wander)
//  Gilding    colour EQ     a passive boost-and-cut pair; its coils swing on hard lows
//  Shackle    vari-mu       STRAIN: the harder it works the quicker it lets go, so it breathes; RATTLE: it shakes
//  Covenant   bus glue      OATH: mid and side held to separate vows instead of one
//  Scroll     tape          wow, flutter, head bump, hiss, speed, hysteresis; AGE: worn tape that drops out
//  Shear      clipper       four edges, oversampled; SHATTER: what is cut off comes back as crackle
//  Wings      width         FLAP: the width breathes slowly in and out
//  Absolve    resonance     sixteen bands that each dip only while they ring above their neighbours
//  Pilgrim    distance      the kit's distance curve; WANDER: the source walks, nearer and farther, left and right
//  Flagellant compressor    GUILT (it remembers its penance), SACRIFICE (what it takes comes back as warmth),
//                           HERESY (it listens to width or tilt instead of level), three Voices

#include "SanctumModules.h"
#include "SkDistance.h"

namespace snc::an
{
    // a peak follower with separate attack and release
    struct Env
    {
        double v = 0.0, a = 0.1, r = 0.001;
        void set (double attS, double relS, double rate) { a = onePoleCoef (attS, rate); r = onePoleCoef (relS, rate); }
        double run (double x) { v += (x > v ? a : r) * (x - v); return v; }
    };

    // tanh with first-order ADAA, no bias
    struct Tanh
    {
        Adaa a;
        void reset() { a.reset(); }
        double run (double x) { return a.run (x, [] (double v) { return std::tanh (v); }, [] (double v) { return Sat::logCosh (v); }); }
    };

    // straight up to t, then a tanh shoulder into 1: a clip that leaves everything below t alone; F is its antiderivative
    struct Knee
    {
        static double f (double u, double t)
        {
            const double a = std::abs (u);
            return a <= t ? u : std::copysign (t + (1.0 - t) * std::tanh ((a - t) / (1.0 - t)), u);
        }
        static double F (double u, double t)
        {
            const double a = std::abs (u);
            return a <= t ? 0.5 * u * u : 0.5 * t * t + t * (a - t) + (1.0 - t) * (1.0 - t) * Sat::logCosh ((a - t) / (1.0 - t));
        }
    };

    // a DC blocker
    struct Dc
    {
        double x1 = 0.0, y1 = 0.0, r = 0.9995;
        void prepare (double rate, double hz = 8.0) { r = 1.0 - 2.0 * kPi * hz / rate; }
        void reset() { x1 = y1 = 0.0; }
        double run (double x) { const double y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    };

    // a decaying sine, struck: y = 2 r cos (w) y1 - r^2 y2
    struct Bell
    {
        double y1 = 0.0, y2 = 0.0, b1 = 0.0, b2 = 0.0;
        void reset() { y1 = y2 = 0.0; }
        void strike (double hz, double decayS, double amp, double rate)
        {
            const double w = 2.0 * kPi * std::clamp (hz, 20.0, rate * 0.45) / rate, rr = std::exp (-6.9 / (decayS * rate));
            b1 = 2.0 * rr * std::cos (w); b2 = rr * rr;
            y1 += amp * std::sin (w);
        }
        double run() { const double y = b1 * y1 - b2 * y2; y2 = y1; y1 = y; return y; }
    };

    //==========================================================================
    // VIGIL: the gate. Opens above Threshold (with 4 dB of hysteresis and a 30 ms hold so it does not chatter), closes
    // over Release. Range: how far it closes. Key: a high pass on what it listens to (so the low end does not hold it
    // open). DARKEN: as it closes, a low pass falls over the sound as well, so the tail goes dark and far before it goes
    // quiet. The threshold is born off its marking and wanders a few tenths of a dB.
    class Vigil : public Analog
    {
    public:
        struct Params { bool in = true; double thr = -50.0, range = 40.0, rel = 150.0, darken = 0.0, key = 80.0; };
        Vigil() { who = 9; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            drift.prepare (r, 0x7101u, 0.25);
            env.set (0.0003, 0.02, r);
            openC = onePoleCoef (0.0008, r);
            holdN = (int) (0.03 * r);
            reset();
        }
        void reset() { key.reset(); dark.reset(); env.v = 0.0; gv = 0.0; open = false; hold = 0; ctl = 0; }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            closeC = onePoleCoef (std::max (0.005, p.rel * 0.001 * mul (1)) / 4.0, rate);
            rangeG = dbToLin (-p.range);
            if (snapNow) { fade.snap(); update(); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            if (ctl-- <= 0) { ctl = kCtl - 1; update(); }
            key.step(); dark.step();
            double pk = 0.0;
            for (int c = 0; c < f.n; ++c) if (f.use (c)) pk = std::max (pk, std::abs (key.process (f.x[c], c)));
            const double lvl = linToDb (env.run (pk) + 1.0e-9);
            const double thr = prm.thr + 0.4 * dr() * driftV + 20.0 * tol (2);
            if (lvl > thr) { open = true; hold = holdN; }
            else if (lvl < thr - 4.0) { if (hold > 0) --hold; else open = false; }
            gv += (open ? openC : closeC) * ((open ? 1.0 : 0.0) - gv);
            if (mix <= 0.0) return;
            const double d = prm.darken / 100.0;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                const double lp = dark.process (x, c);
                const double shut = rangeG * (x + d * (lp - x));
                const double y = gv * (x + d * (1.0 - gv) * (lp - x)) + (1.0 - gv) * shut;
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterOpen() const { return gv; }
        double inMix() const { return fade.mix; }
        double work() const { return 0.2 * gv; }
    private:
        void update()
        {
            driftV = drift.tick (kCtl);
            key.set (Svf::highpass, prm.key * mul (3), 0.6, 0.0, rate);
            dark.set (Svf::lowpass, (300.0 + 6200.0 * gv * gv) * mul (4) * (1.0 + 0.01 * driftV), 0.6, 0.0, rate);
        }
        double rate = 48000.0, gv = 0.0, openC = 0.1, closeC = 0.001, rangeG = 0.01, driftV = 0.0;
        Params prm; InFade fade; Drift drift; Env env; Svf key, dark;
        bool open = false; int hold = 0, holdN = 1440, ctl = 0;
    };

    //==========================================================================
    // SEAL: the wax limiter. No look-ahead (no latency): a fast peak detector with a knee, and a release in two parts
    // like an optical cell: a quick one (Release) and a slow one that builds while it works. WAX sets the knee (0 to
    // 9 dB), how much of the slow release it uses, and the warmth (even harmonics) that rises with what it holds.
    // A soft safety stage keeps the peaks at Ceiling.
    class Seal : public Analog
    {
    public:
        struct Params { bool in = true; double gain = 0.0, ceil = -0.3, rel = 120.0, wax = 40.0; };
        Seal() { who = 10; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (auto& c : col) c.prepare (r);
            gGain.prepare (r, 0.04); gCeil.prepare (r, 0.04);
            attC = onePoleCoef (0.0002, r);
            slowAtt = onePoleCoef (0.25, r); slowRel = onePoleCoef (1.8, r);
            reset();
        }
        void reset() { for (auto& c : col) { c.reset(); c.sat.bias = 0.12; } grF = grS = 0.0; meter = 0.0; for (auto& a : safe) a.reset(); }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gGain.t = dbToLin (p.gain); gCeil.t = dbToLin (p.ceil);
            relC = onePoleCoef (std::max (0.005, p.rel * 0.001 * mul (1)), rate);
            slowRel = onePoleCoef (1.8 * mul (2), rate);
            if (snapNow) { gGain.snap (gGain.t); gCeil.snap (gCeil.t); fade.snap(); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            gGain.next(); gCeil.next();
            const double g = gGain.v, cl = gCeil.v, cdb = linToDb (cl);
            const double wax = prm.wax / 100.0, knee = 9.0 * wax + 0.5;
            double pk = 0.0;
            for (int c = 0; c < f.n; ++c) if (f.use (c)) pk = std::max (pk, std::abs (f.x[c] * g));
            const double over = linToDb (pk + 1.0e-9) - cdb + 0.5 * sag();
            double want = 0.0;
            if (over > knee * 0.5) want = over;
            else if (over > -knee * 0.5) want = (over + knee * 0.5) * (over + knee * 0.5) / (2.0 * knee);
            grF += (want > grF ? attC : relC) * (want - grF);
            grS += (want > grS ? slowAtt : slowRel) * (want - grS);
            const double gr = std::max (grF, 0.85 * wax * grS);
            meter = std::max (gr, meter - 8.0 / rate);
            const double gl = dbToLin (-gr);
            const double k = 1.0 + 0.45 * wax * std::min (gr, 12.0);
            if (mix <= 0.0) return;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                double y = col[c].process (x * g * gl, k * mul (60u + (uint32_t) c), 4.0);
                y = cl * safe[c].run (y / cl, [] (double u) { return Knee::f (u, 0.75); }, [] (double u) { return Knee::F (u, 0.75); });   // the safety: only the last 2.5 dB
                y = std::clamp (y, -cl, cl);
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterGrDb() const { return meter; }
        double meterWax() const { return std::min (1.0, grS / 6.0) * prm.wax / 100.0; }
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, meter / 6.0); }
    private:
        double rate = 48000.0, grF = 0.0, grS = 0.0, meter = 0.0, attC = 0.5, relC = 0.001, slowAtt = 0.0001, slowRel = 0.0001;
        Params prm; InFade fade; Glide gGain, gCeil; Colour col[kMaxCh]; Adaa safe[kMaxCh];
    };

    //==========================================================================
    // STRIKE: transients. A fast and a slow follower; where the fast one leads, that is the attack; where the slow one
    // lingers, the sustain. Attack and Sustain push either up or down (-100..100 %), Speed sets how long an attack is.
    // ANVIL: each new hit rings a small struck bell, two inharmonic partials at Tune (the second at 2.76 x), decaying
    // in a quarter of a second, as loud as the hit. Its pitch wanders a little, as metal never rings twice the same.
    class Strike : public Analog
    {
    public:
        struct Params { bool in = true; double attack = 0.0, sustain = 0.0, speed = 10.0, anvil = 0.0, tune = 220.0; };
        Strike() { who = 11; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            drift.prepare (r, 0x7301u, 0.4);
            gG.prepare (r, 0.0015);
            flashFall = std::exp (-1.0 / (0.25 * r));
            reset();
        }
        void reset() { fast.v = slow.v = 0.0; gG.snap (1.0); for (auto& b : bell) b.reset(); guard = 0; flash = 0.0; armed = true; for (auto& t : tn) t.reset(); }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            const double s = std::max (1.0, p.speed) * 0.001 * mul (1);
            fast.set (0.0004, s, rate);
            slow.set (s * 4.0, s * 18.0, rate);
            if (snapNow) fade.snap();
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            double a = 0.0;
            for (int c = 0; c < f.n; ++c) if (f.use (c)) a = std::max (a, std::abs (f.x[c]));
            const double fd = linToDb (fast.run (a) + 1.0e-9), sd = linToDb (slow.run (a) + 1.0e-9);
            const double lead = std::clamp (fd - sd, 0.0, 24.0), lag = std::clamp (sd - fd, 0.0, 24.0);
            const double db = 1.0 * (prm.attack / 100.0 * lead + prm.sustain / 100.0 * lag);   // 0.6 before 0.10
            gG.t = dbToLin (std::clamp (db, -24.0, 18.0));
            const double g = gG.next();
            // the anvil: a new hit (the fast follower 6 dB over the slow one, not within 60 ms of the last)
            if (guard > 0) --guard;
            if (lead > 6.0 && armed && guard == 0 && fd > -50.0)
            {
                armed = false; guard = (int) (0.06 * rate);
                const double amp = prm.anvil / 100.0 * dbToLin (fd) * 0.6;
                const double t = prm.tune * mul (2) * (1.0 + 0.012 * dr() * drift.tick (64));
                if (amp > 0.0) { bell[0].strike (t, 0.25, amp, rate); bell[1].strike (t * 2.76 * mul (3), 0.12, amp * 0.55, rate); }
                flash = std::min (1.0, dbToLin (fd) * 4.0);
            }
            if (lead < 2.0) armed = true;
            flash *= flashFall;
            const double ring = bell[0].run() + bell[1].run();
            if (mix <= 0.0) return;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                const double y = x * g + (c < 3 ? tn[c].run (ring) : 0.0);
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterFlash() const { return flash; }
        double meterGainDb() const { return linToDb (gG.v); }
        double inMix() const { return fade.mix; }
        double work() const { return 0.3 * flash; }
    private:
        double rate = 48000.0, flash = 0.0, flashFall = 0.9999;
        Params prm; InFade fade; Drift drift; Env fast, slow; Glide gG; Bell bell[2]; Tanh tn[3];
        int guard = 0; bool armed = true;
    };

    //==========================================================================
    // CHOIR: chorus and doubler on the front pair. One to four voices, each a delay that a slow sine moves, each at its
    // own rate and its own drifting phase, spread across Width. AGE: the darkness, the clock noise and the soft grit of
    // a bucket-brigade line (its clock whine rises with Age, faintly, only while the sound plays). Mix: the voices against
    // the dry. The other channels pass.
    class Choir : public Analog
    {
    public:
        struct Params { bool in = true; int voices = 2; double rate = 0.6, depth = 40.0, width = 70.0, age = 30.0, mix = 50.0; };
        Choir() { who = 12; }
        void prepare (double r)
        {
            rt = r; fade.prepare (r);
            line.init ((int) (0.06 * r));
            for (int i = 0; i < 4; ++i) drift[i].prepare (r, 0x7501u + (uint32_t) i * 977u, 0.2);
            rng.seed (0x7555u);
            gDepth.prepare (r, 0.05); gMix.prepare (r, 0.05); gAge.prepare (r, 0.05);
            reset();
        }
        void reset() { line.clear(); ph[0] = 0.0; ph[1] = 0.25; ph[2] = 0.5; ph[3] = 0.75; lp.reset(); for (auto& t : tn) t.reset(); ctl = 0; lvl = 0.0; }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gDepth.t = p.depth / 100.0; gMix.t = p.mix / 100.0; gAge.t = p.age / 100.0;
            if (snapNow) { gDepth.snap (gDepth.t); gMix.snap (gMix.t); gAge.snap (gAge.t); fade.snap(); update(); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            gDepth.next(); gMix.next(); gAge.next();
            if (ctl-- <= 0) { ctl = kCtl - 1; update(); }
            lp.step();
            const bool st = f.n >= 2;
            const double in = st ? 0.5 * (f.x[0] + f.x[1]) : f.x[0];
            line.push (in);
            lvl += 0.002 * (std::abs (in) - lvl);
            const int nv = std::clamp (prm.voices, 1, 4);
            static const double mulR[4] = { 1.0, 1.13, 0.87, 1.31 }, base[4] = { 11.0, 15.0, 19.0, 23.0 };
            double wl = 0.0, wr = 0.0;
            for (int i = 0; i < nv; ++i)
            {
                ph[i] += prm.rate * mulR[i] * mul (10u + (uint32_t) i) * (1.0 + 0.05 * dr() * dv[i]) / rt;
                if (ph[i] >= 1.0) ph[i] -= 1.0;
                lfo[i] = std::sin (2.0 * kPi * ph[i]);
                const double ms = base[i] * mul (20u + (uint32_t) i) + gDepth.v * 10.0 * lfo[i];
                const double v = line.read (ms * 0.001 * rt);
                const double pan = nv == 1 ? 0.5 : 0.5 + (prm.width / 100.0) * (((double) i / (double) (nv - 1)) - 0.5);
                wl += v * std::cos (pan * 0.5 * kPi); wr += v * std::sin (pan * 0.5 * kPi);
            }
            const double norm = 1.0 / std::sqrt ((double) nv);
            const double age = gAge.v;
            const double gate = std::min (1.0, lvl * 30.0);
            const double grit = (0.0024 * rng.next() + 0.0015 * std::sin (ph[0] * 9000.0)) * age * gate;   // clock noise and whine (0.15: three times)
            const double k = 1.0 + 6.0 * age;   // 0.15: the bucket brigade overloads twice as hard
            wl = tn[0].run ((lp.process (wl * norm, 0) + grit) * k) / k;
            wr = tn[1].run ((lp.process (wr * norm, 1) + grit) * k) / k;
            if (mix <= 0.0) return;
            const double m = gMix.v;
            if (st)
            {
                for (int c = 0; c < 2; ++c)
                {
                    const double x = f.x[c], w = c == 0 ? wl : wr;
                    const double y = x * (1.0 - 0.3 * m) + w * m * 0.75;
                    f.x[c] = x + mix * (y - x);
                }
            }
            else
            {
                const double x = f.x[0], y = x * (1.0 - 0.3 * m) + 0.53 * (wl + wr) * m;
                f.x[0] = x + mix * (y - x);
            }
        }
        double meterVoice (int i) const { return i < std::clamp (prm.voices, 1, 4) ? lfo[i] : -2.0; }
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, lvl * 2.0); }
    private:
        void update()
        {
            for (int i = 0; i < 4; ++i) dv[i] = drift[i].tick (kCtl);
            lp.set (Svf::lowpass, 12000.0 * std::pow (0.25, gAge.v) * mul (5), 0.6, 0.0, rt);
        }
        double rt = 48000.0, ph[4] {}, lfo[4] {}, dv[4] {}, lvl = 0.0;
        Params prm; InFade fade; Line line; Drift drift[4]; Rng rng; Glide gDepth, gMix, gAge; Svf lp; Tanh tn[2];
        int ctl = 0;
    };

    //==========================================================================
    // ECHOES: a tape delay on the front pair. Time (the tape speeds up or slows when it changes, so the pitch bends, as a
    // real one does), Feedback through Tone (darker or thinner each time round) and a saturating loop, WEAR (wow, flutter
    // and how hard the loop saturates), SCATTER (two more heads, ahead of and behind the main one, that drift on their
    // own), Ping Pong (the repeats cross sides), Mix (the repeats added to the dry).
    class Echoes : public Analog
    {
    public:
        struct Params { bool in = true; double time = 320.0, fb = 35.0, tone = -20.0, wear = 30.0, scatter = 0.0; bool ping = false; double mix = 25.0; };
        Echoes() { who = 13; }
        void prepare (double r)
        {
            rt = r; fade.prepare (r);
            for (auto& l : line) l.init ((int) (2.1 * r));
            wow.prepare (r, 0x7701u, 0.5); flut.prepare (r, 0x7713u, 6.0);
            sc[0].prepare (r, 0x7721u, 0.3); sc[1].prepare (r, 0x7731u, 0.23);
            rng.seed (0x7777u);
            gTime.prepare (r, 0.25); gMix.prepare (r, 0.05); gFb.prepare (r, 0.05);
            for (auto& d : dc) d.prepare (r, 10.0);
            reset();
        }
        void reset()
        {
            for (auto& l : line) l.clear();
            tone.reset(); for (auto& t : tn) t.reset(); for (auto& d : dc) d.reset(); fbS[0] = fbS[1] = 0.0; ms = 0.0; ctl = 0;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gTime.t = p.time * 0.001 * rt * mul (1); gMix.t = p.mix / 100.0; gFb.t = p.fb / 100.0;
            if (snapNow) { gTime.snap (gTime.t); gMix.snap (gMix.t); gFb.snap (gFb.t); fade.snap(); update(); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            gTime.next(); gMix.next(); gFb.next();
            if (ctl-- <= 0) { ctl = kCtl - 1; update(); }
            tone.step();
            const double wear = prm.wear / 100.0;
            const double mod = 1.0 + wear * dr() * (0.007 * wow.tick() + 0.0016 * flut.tick());
            const double d = std::clamp (gTime.v * mod, 8.0, 2.05 * rt);
            const bool st = f.n >= 2;
            const int nl = st ? 2 : 1;
            const double s0 = sc[0].tick(), s1 = sc[1].tick();
            double wet[2] {};
            for (int c = 0; c < nl; ++c)
            {
                double w = line[c].read (d);
                if (prm.scatter > 0.0)
                {
                    const double s = prm.scatter / 100.0;
                    w += s * 0.55 * line[c].read (std::max (8.0, d * (0.5 + 0.06 * s0)));
                    w += s * 0.35 * line[c].read (std::min (2.05 * rt, d * (1.25 + 0.08 * s1)));
                }
                wet[c] = w;
            }
            for (int c = 0; c < nl; ++c)
            {
                // the loop: tone, a saturating head amp (harder when the rail sags), a DC blocker, a breath of hiss
                double v = tone.process (wet[c], c);
                const double k = (1.0 + 5.0 * wear) * (1.0 + 0.2 * sag());
                v = tn[c].run (v * k) / k;
                fbS[c] = dc[c].run (v) + 0.00003 * wear * rng.next() * std::min (1.0, ms * 400.0);
            }
            const double fb = std::min (0.95, gFb.v);
            if (st)
            {
                const double inL = prm.ping ? 0.5 * (f.x[0] + f.x[1]) : f.x[0], inR = prm.ping ? 0.0 : f.x[1];
                line[0].push (inL + fb * (prm.ping ? fbS[1] : fbS[0]));
                line[1].push (inR + fb * (prm.ping ? fbS[0] : fbS[1]));
            }
            else line[0].push (f.x[0] + fb * fbS[0]);
            ms += 0.0005 * (wet[0] * wet[0] - ms);
            if (mix <= 0.0) return;
            for (int c = 0; c < nl; ++c)
            {
                const double x = f.x[c];
                const double y = x + gMix.v * wet[c];
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterLevel() const { return std::sqrt (ms); }
        double meterReel() const { return gTime.v / rt; }   // seconds of tape between the heads (the reels turn slower for a long time)
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, std::sqrt (ms) * 3.0); }
    private:
        void update()
        {
            const double t = prm.tone / 100.0;
            if (t < 0.0) tone.set (Svf::lowpass, 9000.0 * std::pow (0.15, -t) * mul (2), 0.65, 0.0, rt);
            else tone.set (Svf::highpass, 60.0 * std::pow (14.0, t) * mul (2), 0.65, 0.0, rt);
        }
        double rt = 48000.0, fbS[2] {}, ms = 0.0;
        Params prm; InFade fade; Line line[2]; Drift wow, flut, sc[2]; Rng rng; Glide gTime, gMix, gFb; Svf tone; Tanh tn[2]; Dc dc[2];
        int ctl = 0;
    };

    //==========================================================================
    // GILDING: a passive colour EQ. The lows have a boost and a cut: the cut sits a little higher and narrower, so both up
    // give a bump with a dip above it (the trick passive program EQs are loved for). The highs: a broad boost at a chosen
    // frequency and a shelf cut at 10 kHz. After it, a tube make-up stage whose warmth rises with the boosts, and an output
    // transformer. Its coils swing: on a hard low hit the low boost slides up and narrows for a moment.
    class Gilding : public Analog
    {
    public:
        struct Params { bool in = true; double lowBoost = 0.0, lowAtten = 0.0; int lowFreq = 1; double highBoost = 0.0; int highFreq = 3; double highAtten = 0.0; };
        static constexpr double kLowHz[4] = { 20.0, 30.0, 60.0, 100.0 };
        static constexpr double kHighHz[7] = { 3000.0, 4000.0, 5000.0, 8000.0, 10000.0, 12000.0, 16000.0 };
        Gilding() { who = 14; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            drift.prepare (r, 0x7901u, 0.3);
            for (auto& c : col) c.prepare (r);
            for (auto& i : iron) i.prepare (r, 90.0, 0.35);
            for (auto* g : { &gLb, &gLa, &gHb, &gHa }) g->prepare (r * (1.0 / kCtl), 0.05);
            swA = onePoleCoef (0.003, r); swR = onePoleCoef (0.2, r); lowC = onePoleCoef (1.0 / (2.0 * kPi * 120.0), r);
            reset();
        }
        void reset()
        {
            lb.reset(); la.reset(); hb.reset(); ha.reset(); for (auto& c : col) { c.reset(); c.sat.bias = 0.1; }
            for (auto& i : iron) i.reset();
            ctl = 0; heat = 0.0; swEnv = 0.0; std::fill (lowSt, lowSt + kMaxCh, 0.0);
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gLb.t = p.lowBoost; gLa.t = p.lowAtten; gHb.t = p.highBoost; gHa.t = p.highAtten;
            if (snapNow) { gLb.snap (gLb.t); gLa.snap (gLa.t); gHb.snap (gHb.t); gHa.snap (gHa.t); fade.snap(); update (false); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            double lo = 0.0;
            for (int c = 0; c < f.n; ++c) { if (! f.use (c)) continue; lowSt[c] += lowC * (f.x[c] - lowSt[c]); lo = std::max (lo, std::abs (lowSt[c])); }
            swEnv += (lo > swEnv ? swA : swR) * (lo - swEnv);
            if (ctl-- <= 0) { ctl = kCtl - 1; gLb.next(); gLa.next(); gHb.next(); gHa.next(); update (true); }
            lb.step(); la.step(); hb.step(); ha.step();
            const double k = (1.0 + 0.1 * (gLb.v + gHb.v)) * (1.0 + 0.2 * sag());
            if (mix <= 0.0) return;
            double h2 = 0.0, x2 = 0.0;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                const double y = ha.process (hb.process (la.process (lb.process (x, c), c), c), c);
                double z = col[c].process (y, k * mul (60u + (uint32_t) c), 3.6);
                z = iron[c].process (z, 1.0 + 0.14 * gLb.v, sag());
                h2 += (z - y) * (z - y); x2 += y * y;
                f.x[c] = x + mix * (z - x);
            }
            heat += 0.002 * ((x2 > 1.0e-12 ? std::sqrt (h2 / x2) : 0.0) - heat);
        }
        double meterHeat() const { return heat; }
        double meterSwing() const { return swingNow; }
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, heat * 3.0); }
    private:
        void update (bool ramp)
        {
            const double dv = 1.0 + 0.01 * dr() * drift.tick (kCtl);
            swingNow = std::clamp (linToDb (swEnv + 1.0e-9) / 18.0 + 1.0, 0.0, 1.0);
            const double sw = 1.0 + 0.3 * swingNow * swingNow;
            const double lf = kLowHz[std::clamp (prm.lowFreq, 0, 3)] * dv * mul (1), hf = kHighHz[std::clamp (prm.highFreq, 0, 6)] * dv * mul (2);
            lb.set (Svf::lowShelf, lf * 1.4 * sw, 0.55 * sw, gLb.v * 1.35, rate, ramp);
            la.set (Svf::lowShelf, lf * 2.6, 0.75, -gLa.v * 1.1, rate, ramp);
            hb.set (Svf::bell, hf, 0.6, gHb.v * 1.6, rate, ramp);
            ha.set (Svf::highShelf, 10000.0 * dv * mul (3), 0.6, -gHa.v * 1.6, rate, ramp);
        }
        double rate = 48000.0, heat = 0.0, swEnv = 0.0, swA = 0.1, swR = 0.001, lowC = 0.01, swingNow = 0.0, lowSt[kMaxCh] {};
        Params prm; InFade fade; Drift drift; Svf lb, la, hb, ha; Colour col[kMaxCh]; Iron iron[kMaxCh]; Glide gLb, gLa, gHb, gHa;
        int ctl = 0;
    };

    //==========================================================================
    // SHACKLE: a variable-mu compressor (the gain of a tube that bends with its bias): the more it works the harder it
    // presses, with no fixed ratio. Squeeze drives it (and sets its own make-up). Speed: Slow, Medium, Fast. STRAIN: the
    // release speeds up the harder it works, so it pumps and breathes. RATTLE: what it holds makes it shake, a quick
    // tremble of the gain and a grain of grit, both following the gain reduction. Mix: parallel.
    class Shackle : public Analog
    {
    public:
        struct Params { bool in = true; double squeeze = 30.0; int speed = 1; double strain = 40.0, rattle = 10.0, mix = 100.0; };
        Shackle() { who = 15; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (auto& c : col) c.prepare (r);
            drift.prepare (r, 0x7b01u, 0.3); shake.prepare (r, 0x7b11u, 11.0);
            rng.seed (0x7bbbu);
            gMix.prepare (r, 0.05); gSq.prepare (r, 0.05);
            det.set (0.0005, 0.03, r);
            reset();
        }
        void reset() { gr = 0.0; meter = 0.0; for (auto& c : col) { c.reset(); c.sat.bias = 0.2; } det.v = 0.0; }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            static const double att[3] = { 0.03, 0.01, 0.002 }, rel[3] = { 1.2, 0.4, 0.12 };
            const int s = std::clamp (p.speed, 0, 2);
            attC = onePoleCoef (att[s] * mul (1), rate); relS = rel[s] * mul (2);
            gMix.t = p.mix / 100.0; gSq.t = p.squeeze;
            if (snapNow) { gMix.snap (gMix.t); gSq.snap (gSq.t); fade.snap(); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            gMix.next(); gSq.next();
            const double drive = gSq.v * 0.36;   // 0..36 dB into the detector (0..24 before 0.10)
            double pk = 0.0;
            for (int c = 0; c < f.n; ++c) if (f.use (c)) pk = std::max (pk, std::abs (f.x[c]));
            const double lv = linToDb (det.run (pk) + 1.0e-9) + drive + 0.3 * dr() * drift.tick() + 20.0 * tol (3);
            const double over = lv + 8.0;
            // vari-mu: the ratio grows with how far over it is (about 1.5:1 at first, nearly 6:1 deep in)
            const double want = over > 0.0 ? over * (1.0 - 1.0 / (1.5 + 0.18 * over)) : 0.0;
            const double norm = std::min (1.0, gr / 12.0);
            const double relC = onePoleCoef (relS / (1.0 + 15.0 * prm.strain / 100.0 * norm), rate);   // 0.15: three times the breath (was 5)
            gr += (want > gr ? attC : relC) * (want - gr);
            const double rat = prm.rattle / 100.0;
            const double shook = std::max (0.0, gr * (1.0 + 1.2 * rat * norm * shake.tick()));   // 0.15: three times the shake (was 0.4)
            meter = shook;
            const double make = drive * 0.45 - 0.4 * sag();
            const double gl = dbToLin (make - shook);
            const double k = (1.0 + 0.16 * std::min (gr, 15.0)) * (1.0 + 0.25 * sag());
            if (mix <= 0.0) return;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                double y = col[c].process (x * gl, k * mul (60u + (uint32_t) c), 3.0);
                y += 0.004 * rat * norm * std::abs (y) * rng.next();
                y = x + gMix.v * (y - x);
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterGrDb() const { return meter; }
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, gr / 12.0); }
    private:
        double rate = 48000.0, gr = 0.0, meter = 0.0, attC = 0.01, relS = 0.4;
        Params prm; InFade fade; Colour col[kMaxCh]; Drift drift, shake; Rng rng; Glide gMix, gSq; Env det;
    };

    //==========================================================================
    // COVENANT: bus glue. A feed-forward VCA compressor with stepped Ratio, Attack and Release (Auto: a fast and a slow
    // release together), a soft 4 dB knee, a fixed high pass on its listening side, its own make-up, an output transformer,
    // and Mix. OATH: off, the channels are bound by one vow (one gain for all); on, mid and side keep separate vows, so the
    // centre can be held without the width collapsing.
    class Covenant : public Analog
    {
    public:
        struct Params { bool in = true; double thr = -12.0; int ratio = 1, attack = 3, release = 4; double mix = 100.0; bool oath = false; };
        static constexpr double kRatio[4] = { 1.5, 2.0, 4.0, 10.0 };
        static constexpr double kAtt[6] = { 0.1, 0.3, 1.0, 3.0, 10.0, 30.0 };
        static constexpr double kRel[5] = { 0.1, 0.3, 0.6, 1.2, -1.0 };
        Covenant() { who = 16; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (auto& c : col) c.prepare (r);
            for (auto& i : iron) i.prepare (r, 100.0, 0.3);
            drift.prepare (r, 0x7d01u, 0.3);
            gMix.prepare (r, 0.05); gThr.prepare (r, 0.05);
            hp.set (Svf::highpass, 60.0, 0.6, 0.0, r, false);
            reset();
        }
        void reset() { for (auto& g : gr) g = 0.0; for (auto& g : grSlow) g = 0.0; for (auto& c : col) { c.reset(); c.sat.bias = 0.03; } for (auto& i : iron) i.reset(); hp.reset(); meter = 0.0; }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            attC = onePoleCoef (kAtt[std::clamp (p.attack, 0, 5)] * 0.001 * mul (1), rate);
            const double rel = kRel[std::clamp (p.release, 0, 4)];
            autoRel = rel < 0.0;
            relC = onePoleCoef ((autoRel ? 0.1 : rel) * mul (2), rate); relSlowC = onePoleCoef (1.2 * mul (2), rate);
            gMix.t = p.mix / 100.0; gThr.t = p.thr;
            if (snapNow) { gMix.snap (gMix.t); gThr.snap (gThr.t); fade.snap(); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            gMix.next(); gThr.next();
            const double ratio = kRatio[std::clamp (prm.ratio, 0, 3)] * mul (4);
            const double thr = gThr.v + 0.2 * dr() * drift.tick() + 20.0 * tol (3);
            auto want = [&] (double lin)
            {
                const double over = linToDb (lin + 1.0e-9) - thr;
                const double knee = 4.0;
                double o = 0.0;
                if (over > knee * 0.5) o = over; else if (over > -knee * 0.5) o = (over + knee * 0.5) * (over + knee * 0.5) / (2.0 * knee);
                return o * (1.0 - 1.0 / ratio);
            };
            auto follow = [&] (int i, double w)
            {
                gr[i] += (w > gr[i] ? attC : relC) * (w - gr[i]);
                if (autoRel) { grSlow[i] += (w > grSlow[i] ? attC : relSlowC) * (w - grSlow[i]); return std::max (gr[i], 0.6 * grSlow[i]); }
                return gr[i];
            };
            const double make = -std::min (0.0, thr) * (1.0 - 1.0 / ratio) * 0.35 - 0.3 * sag();
            double g0 = 1.0, g1 = 1.0;
            const bool ms = prm.oath && f.n >= 2;
            if (ms)
            {
                const double m = 0.5 * (f.x[0] + f.x[1]), s = 0.5 * (f.x[0] - f.x[1]);
                const double gm = follow (0, want (std::abs (hp.process (m, 0)) * 1.41)), gs = follow (1, want (std::abs (hp.process (s, 1)) * 1.41));
                g0 = dbToLin (make - gm); g1 = dbToLin (make - gs);
                meter = std::max (gm, gs); meterSide = gs; meterMid = gm;
            }
            else
            {
                double pk = 0.0;
                for (int c = 0; c < f.n; ++c) if (f.use (c)) pk = std::max (pk, std::abs (hp.process (f.x[c], c)));
                const double g = follow (0, want (pk));
                g0 = g1 = dbToLin (make - g);
                meter = meterMid = meterSide = g;
            }
            const double k = 1.0 + 0.03 * meter;
            if (mix <= 0.0) return;
            auto stage = [&] (int c, double y) { return iron[c].process (col[c].process (y, k * mul (60u + (uint32_t) c), 3.0), 1.0, sag()); };
            if (ms)
            {
                const double m = 0.5 * (f.x[0] + f.x[1]) * g0, s = 0.5 * (f.x[0] - f.x[1]) * g1;
                const double y[2] = { m + s, m - s };
                for (int c = 0; c < 2; ++c) { const double x = f.x[c]; double z = stage (c, y[c]); z = x + gMix.v * (z - x); f.x[c] = x + mix * (z - x); }
                for (int c = 2; c < f.n; ++c) if (f.use (c)) { const double x = f.x[c]; double z = stage (c, x * g0); z = x + gMix.v * (z - x); f.x[c] = x + mix * (z - x); }
            }
            else
                for (int c = 0; c < f.n; ++c)
                {
                    if (! f.use (c)) continue;
                    const double x = f.x[c];
                    double z = stage (c, x * g0);
                    z = x + gMix.v * (z - x);
                    f.x[c] = x + mix * (z - x);
                }
        }
        double meterGrDb() const { return meter; }
        double meterMidDb() const { return meterMid; }
        double meterSideDb() const { return meterSide; }
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, meter / 10.0); }
    private:
        double rate = 48000.0, gr[2] {}, grSlow[2] {}, meter = 0.0, meterMid = 0.0, meterSide = 0.0, attC = 0.01, relC = 0.001, relSlowC = 0.0001;
        bool autoRel = true;
        Params prm; InFade fade; Colour col[kMaxCh]; Iron iron[kMaxCh]; Drift drift; Glide gMix, gThr; Svf hp;
    };

    //==========================================================================
    // SCROLL: a tape machine. Record (Drive): pre-emphasis, then the tape's magnetic curve with its memory (hysteresis,
    // oversampled), then de-emphasis, so the top rounds first. The playback head: a bump in the lows at a frequency set
    // by the tape Speed (7.5, 15, 30 ips), the highs rolling off sooner at slower speeds, wow (slow) and flutter (quick)
    // pulling the pitch about, and Hiss, which breathes with the sound as under noise reduction (silence stays silent).
    // AGE: worn tape. The highs dull, and now and then the oxide thins and the sound drops out for a moment.
    // The heads sit a few milliseconds apart: that is this card's latency.
    class Scroll : public Analog
    {
    public:
        struct Params { bool in = true; double drive = 30.0, wow = 20.0, flutter = 20.0, bump = 50.0, hiss = 0.0; int speed = 1; double age = 0.0; };
        Scroll() { who = 17; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (auto& l : line) l.init ((int) (0.012 * r));
            base = std::round (0.004 * r);
            wowD.prepare (r, 0x7f01u, 0.45); flutD.prepare (r, 0x7f13u, 9.0);
            rng.seed (0x7fffu); drop.seed (0x7f77u);
            gDrive.prepare (r, 0.05);
            for (auto& d : dc) d.prepare (r, 6.0);
            hissEnv.set (0.02, 0.4, r);
            dropC = onePoleCoef (0.012, r);
            reset();
        }
        void reset()
        {
            for (auto& l : line) l.clear();
            pre.reset(); post.reset(); bumpF.reset(); dip.reset(); hf.reset(); hissHp.reset();
            for (auto& a : adaa) a.reset();
            for (auto& m : mem) m = 0.0;
            for (auto& d : dc) d.reset();
            os.reset();
            ph = 0.0; ctl = 0; hissEnv.v = 0.0; dropG = 1.0; dropT = 1.0; dropLeft = 0; nextDrop = (int) (rate * 2.0); lvl = 0.0;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gDrive.t = p.drive / 100.0;
            if (snapNow) { gDrive.snap (gDrive.t); fade.snap(); update (false); }
        }
        int latency() const { return (int) base; }
        void process (Frame& f)
        {
            const double mix = fade.next();
            gDrive.next();
            if (ctl-- <= 0) { ctl = kCtl - 1; update (true); }
            pre.step(); post.step(); bumpF.step(); dip.step(); hf.step(); hissHp.step();
            // wow and flutter: a sine and the 1/f drift, for the slow pull; a quicker drift for the flutter
            static const double ipsMul[3] = { 1.6, 1.0, 0.6 };
            const double sp = ipsMul[std::clamp (prm.speed, 0, 2)];
            ph += 0.55 * mul (1) / rate; if (ph >= 1.0) ph -= 1.0;
            // 0.15: the knobs reach four times as far at the top (about 100 cents of wow at 100 %, it was 24), nearly the same low down
            auto far = [] (double v) { const double a = v / 100.0; return a * (1.0 + 3.0 * a * a); };
            const double w = far (prm.wow) * sp * (0.6 * std::sin (2.0 * kPi * ph) + 0.6 * dr() * wowD.tick());
            const double fl = far (prm.flutter) * sp * flutD.tick();
            const double d = base + (w * 0.0016 + fl * 0.00015) * rate;   // up to about 0.25 % of pitch
            // the dropouts: Age makes them come more often and dig deeper
            const double age = prm.age / 100.0;
            if (age > 0.0)
            {
                if (dropLeft > 0) { if (--dropLeft == 0) dropT = 1.0; }
                else if (--nextDrop <= 0)
                {
                    dropT = dbToLin (-(3.0 + 18.0 * age * (0.5 + 0.5 * std::abs (drop.next()))));
                    dropLeft = (int) (rate * (0.02 + 0.06 * std::abs (drop.next())));
                    nextDrop = (int) (rate * (0.6 + 6.0 * (1.0 - age) + 2.0 * std::abs (drop.next())));
                }
            }
            else dropT = 1.0;
            dropG += dropC * (dropT - dropG);
            const double k = (0.6 + 6.4 * gDrive.v) * (1.0 + 0.25 * sag());
            double a = 0.0;
            for (int c = 0; c < f.n; ++c) if (f.use (c)) a = std::max (a, std::abs (f.x[c]));
            const double he = hissEnv.run (a);
            lvl = he;
            const double hissAmt = prm.hiss / 100.0 * 0.004 * std::min (1.0, he * 8.0);
            if (mix <= 0.0)
            {
                for (int c = 0; c < f.n; ++c) line[c].push (f.x[c]);
                for (int c = 0; c < f.n; ++c) f.x[c] = line[c].readInt ((int) base);
                return;
            }
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) { line[c].push (f.x[c]); f.x[c] = line[c].readInt ((int) base); continue; }
                const double x = f.x[c];
                // record: emphasis, the magnetic curve with memory (oversampled), de-emphasis
                const double e = pre.process (x, c);
                const double cm = mul (60u + (uint32_t) c);
                const double s = os.run (c, e * k * cm * 0.5, [this, c] (double u)
                {
                    const double v = u + 0.25 * mem[c];
                    const double y = adaa[c].run (v, [] (double q) { return std::tanh (q); }, [] (double q) { return Sat::logCosh (q); });
                    mem[c] = y;
                    return y * 0.75;
                }) / (k * cm * 0.5);
                double y = dc[c].run (post.process (s, c));
                line[c].push (y);
                // playback: the heads' spacing (with wow and flutter), head bump, the highs lost
                y = line[c].read (std::max (2.0, d));
                y = bumpF.process (y, c);
                y = dip.process (y, c);
                y = hf.process (y, c);
                y = y * dropG + hissAmt * hissHp.process (rng.next(), c);
                f.x[c] = line[c].readInt ((int) base) + mix * (y - line[c].readInt ((int) base));
            }
        }
        double meterReel() const { return ph; }   // the reels' turn, 0..1
        double meterLevel() const { return lvl; }
        double meterDrop() const { return 1.0 - dropG; }
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, lvl * gDrive.v * 3.0); }
    private:
        void update (bool ramp)
        {
            static const double bumpHz[3] = { 50.0, 80.0, 120.0 }, topHz[3] = { 11000.0, 16000.0, 20000.0 };
            const int s = std::clamp (prm.speed, 0, 2);
            const double age = prm.age / 100.0;
            pre.set (Svf::highShelf, 3200.0 * mul (2), 0.7, 6.0, rate, ramp);
            post.set (Svf::highShelf, 3200.0 * mul (2), 0.7, -6.0, rate, ramp);
            bumpF.set (Svf::bell, bumpHz[s] * mul (3), 1.2, 5.0 * prm.bump / 100.0, rate, ramp);
            dip.set (Svf::bell, bumpHz[s] * 2.2 * mul (3), 1.0, -2.0 * prm.bump / 100.0, rate, ramp);
            hf.set (Svf::lowpass, std::min (rate * 0.45, topHz[s] * (1.0 - 0.6 * age) * mul (4)), 0.62, 0.0, rate, ramp);
            hissHp.set (Svf::highpass, 2500.0, 0.6, 0.0, rate, ramp);
        }
        double rate = 48000.0, base = 192.0, ph = 0.0, mem[kMaxCh] {}, dropG = 1.0, dropT = 1.0, dropC = 0.01, lvl = 0.0;
        int dropLeft = 0, nextDrop = 96000, ctl = 0;
        Params prm; InFade fade; Line line[kMaxCh]; Drift wowD, flutD; Rng rng, drop; Glide gDrive; Svf pre, post, bumpF, dip, hf, hissHp;
        Adaa adaa[kMaxCh]; Dc dc[kMaxCh]; Os2 os; Env hissEnv;
    };

    //==========================================================================
    // SHEAR: the clipper, at twice the rate (and with anti-aliased curves). Input drives it, Ceiling is the edge, Output
    // sets the level after. Four edges: Soft (straight to -4.5 dB under the line, then a tanh shoulder), Hard (a straight cut), Tape (soft and lopsided, with memory), Glass
    // (a hard edge that folds a hair back past the line: brittle). SHATTER: what was cut off is not lost: it comes back as
    // crackle, a spray of fine grit that follows how much was cut, darkened so it sits under the sound.
    class Shear : public Analog
    {
    public:
        struct Params { bool in = true; int type = 0; double input = 0.0, ceil = -1.0, output = 0.0, shatter = 0.0; };
        Shear() { who = 18; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            gIn.prepare (r, 0.03); gCeil.prepare (r, 0.03); gOut.prepare (r, 0.03);
            rng.seed (0x8101u);
            crack.set (Svf::bell, 3500.0, 0.9, 0.0, r, false);
            crackLp.set (Svf::lowpass, 6000.0, 0.6, 0.0, r, false);
            reset();
        }
        void reset() { os.reset(); for (auto& a : adaa) a.reset(); for (auto& m : mem) m = 0.0; crack.reset(); crackLp.reset(); inPk = clipAmt = outPk = 0.0; }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gIn.t = dbToLin (p.input); gCeil.t = dbToLin (p.ceil) * mul (1); gOut.t = dbToLin (p.output);
            if (snapNow) { gIn.snap (gIn.t); gCeil.snap (gCeil.t); gOut.snap (gOut.t); fade.snap(); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            gIn.next(); gCeil.next(); gOut.next();
            const double gi = gIn.v, cl = gCeil.v * (1.0 - 0.04 * sag()), go = gOut.v;
            const int t = std::clamp (prm.type, 0, 3);
            double ip = 0.0, cp = 0.0, op = 0.0;
            if (mix <= 0.0) { inPk *= 0.9995; clipAmt *= 0.9995; outPk *= 0.9995; return; }
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c], u = x * gi / cl;
                double residue = 0.0;
                const double y = cl * os.run (c, u, [this, c, t, &residue] (double v)
                {
                    double o;
                    switch (t)
                    {
                        case 0: o = adaa[c].run (v, [] (double q) { return Knee::f (q, 0.6); }, [] (double q) { return Knee::F (q, 0.6); }); break;
                        case 1: o = adaa[c].run (v, [] (double q) { return std::clamp (q, -1.0, 1.0); },
                                                    [] (double q) { const double a = std::abs (q); return a <= 1.0 ? 0.5 * q * q : a - 0.5; }); break;
                        case 2:
                        {
                            // lopsided: tanh biased by 0.12, with the bias's own offset and slope taken off, so silence stays silent
                            const double w = v + 0.15 * mem[c];
                            o = adaa[c].run (w, [] (double q) { return std::tanh (q + 0.12) - std::tanh (0.12); },
                                                [] (double q) { return Sat::logCosh (q + 0.12) - Sat::logCosh (0.12) - std::tanh (0.12) * q; });
                            mem[c] = o;
                            o *= 1.0 / (1.0 + 0.15);
                            break;
                        }
                        default:
                        {
                            // glass: straight up to the line, then a hair of fold back past it
                            const double a = std::abs (v);
                            o = a <= 1.0 ? v : std::copysign (1.0 - 0.08 * std::min (1.0, a - 1.0), v);
                            break;
                        }
                    }
                    residue = std::max (residue, std::abs (v - o));
                    return o;
                });
                double z = y;
                if (prm.shatter > 0.0 && residue > 0.0)
                {
                    // crackle: sparse grains, more and louder the more is cut
                    const double r = rng.next();
                    const double p = std::min (1.0, residue * 0.8);
                    const double grain = std::abs (r) > 1.0 - 0.35 * p ? r * residue * cl : 0.0;
                    z += prm.shatter / 100.0 * 2.7 * crackLp.process (crack.process (grain, c), c);   // 0.15: three times the crackle (was 0.9)
                }
                z *= go;
                ip = std::max (ip, std::abs (x * gi)); cp = std::max (cp, residue); op = std::max (op, std::abs (z));
                f.x[c] = x + mix * (z - x);
            }
            inPk = std::max (ip, inPk * 0.9995); clipAmt = std::max (cp, clipAmt * 0.9993); outPk = std::max (op, outPk * 0.9995);
        }
        double meterIn() const { return inPk; }
        double meterClip() const { return clipAmt; }
        double meterOut() const { return outPk; }
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, clipAmt); }
    private:
        double rate = 48000.0, mem[kMaxCh] {}, inPk = 0.0, clipAmt = 0.0, outPk = 0.0;
        Params prm; InFade fade; Glide gIn, gCeil, gOut; Os2 os; Adaa adaa[kMaxCh]; Rng rng; Svf crack, crackLp;
    };

    //==========================================================================
    // WINGS: width, per pair (front, sides, rears; the centre and the LFE pass). Width 0 to 200 % (mid and side), Bass
    // Mono below a frequency (0: off) so the low end stays centred however wide the top goes, MONO to hear the pair
    // folded down. FLAP: the width breathes, slowly in and out at Rate (with a drift so no two beats match), like wings.
    // A correlation reading for the window.
    class Wings : public Analog
    {
    public:
        struct Params { bool in = true; double width = 100.0, bassMono = 0.0, flap = 0.0, rate = 0.15; bool mono = false; double spread = 0.0; };   // Sanctum 2: spread makes a side out of the middle, so a mono sound opens too
        Wings() { who = 19; }
        void prepare (double r)
        {
            rt = r; fade.prepare (r); monoFade.prepare (r);
            drift.prepare (r, 0x8301u, 0.2);
            gW.prepare (r, 0.04); gS.prepare (r, 0.05);
            for (int i = 0; i < 4; ++i) { static const double ms[4] = { 3.1, 5.3, 8.9, 13.7 }; apN[i] = std::max (2, (int) (ms[i] * 0.001 * r)); ap[i].init (apN[i] + 4); }
            apHp.set (Svf::highpass, 220.0, 0.6, 0.0, r, false); gB.prepare (r, 0.05);
            corrC = onePoleCoef (0.3, r);
            reset();
        }
        void reset() { for (auto& s : low) s.reset(); for (auto& a : ap) a.clear(); apHp.reset(); ph = 0.0; sLR = sLL = sRR = 0.0; ctl = 0; flapNow = 0.0; }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in); monoFade.set (p.mono);
            gW.t = p.width / 100.0 * mul (1); gB.t = p.bassMono; gS.t = p.spread;
            if (snapNow) { gW.snap (gW.t); gB.snap (gB.t); gS.snap (gS.t); fade.snap(); monoFade.snap(); update(); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next(), mo = monoFade.next();
            gW.next(); gB.next(); gS.next();
            if (ctl-- <= 0) { ctl = kCtl - 1; update(); }
            for (auto& s : low) s.step();
            ph += prm.rate * mul (2) * (1.0 + 0.1 * dv) / rt; if (ph >= 1.0) ph -= 1.0;
            flapNow = prm.flap / 100.0 * (0.7 * std::sin (2.0 * kPi * ph) + 0.3 * dv);
            const double w = std::max (0.0, gW.v * (1.0 + 0.9 * flapNow));
            if (f.n >= 2)
            {
                const double l = f.x[0], r = f.x[1];
                sLR += corrC * (l * r - sLR); sLL += corrC * (l * l - sLL); sRR += corrC * (r * r - sRR);
            }
            if (mix <= 0.0 && mo <= 0.0) return;
            static const int pairs[3][2] = { { 0, 1 }, { 4, 5 }, { 6, 7 } };
            for (int p = 0; p < 3; ++p)
            {
                const int a = pairs[p][0], b = pairs[p][1];
                if (b >= f.n || (f.n < 6 && p > 0)) break;
                const double l = f.x[a], r = f.x[b];
                const double m = 0.5 * (l + r);
                double s = 0.5 * (l - r);
                double sOut = s * w;
                if (gB.v > 1.0) { const double sl = low[p].process (s, 0); sOut = (s - sl) * w; }   // the lows of the side are dropped: mono below
                if (p == 0 && gS.v > 1.0e-4)   // four all-passes one after another: the middle, spread in time; it cancels when folded to mono
                {
                    double d = apHp.process (m, 0);
                    for (int i = 0; i < 4; ++i) { const double z = ap[i].readInt (apN[i] - 1), v = d - 0.62 * z; ap[i].push (v); d = z + 0.62 * v; }
                    sOut += gS.v * d;
                }
                double yl = m + sOut, yr = m - sOut;
                yl = l + mix * (yl - l); yr = r + mix * (yr - r);
                if (mo > 0.0) { const double mm = 0.5 * (yl + yr); yl += mo * (mm - yl); yr += mo * (mm - yr); }
                f.x[a] = yl; f.x[b] = yr;
            }
        }
        double meterCorr() const { const double d = std::sqrt (sLL * sRR); return d > 1.0e-12 ? std::clamp (sLR / d, -1.0, 1.0) : 1.0; }
        double meterFlap() const { return flapNow; }
        double inMix() const { return fade.mix; }
        double work() const { return 0.0; }
    private:
        void update()
        {
            dv = drift.tick (kCtl);
            for (auto& s : low) s.set (Svf::lowpass, std::max (5.0, gB.v), 0.707, 0.0, rt);
        }
        double rt = 48000.0, ph = 0.0, dv = 0.0, sLR = 0.0, sLL = 0.0, sRR = 0.0, corrC = 0.001, flapNow = 0.0;
        Params prm; InFade fade, monoFade; Drift drift; Glide gW, gB, gS; Svf low[3], apHp; Line ap[4]; int apN[4] {};
        int ctl = 0;
    };

    //==========================================================================
    // ABSOLVE: the resonance tamer. Sixteen bands, a third of an octave apart from 180 Hz to 11 kHz, listen to the sound.
    // Each band is held against its neighbours (two either side): only while it rings above them by more than a margin
    // (a whistle, a boxy ring, a harsh edge) does a narrow cut open at that band, as deep as the excess (up to 14 dB at
    // full Depth), and close again when the ring stops. Focus: which bands may act (Full, Low, Mid, High). Speed: how
    // quickly. Sharp: how narrow the cuts are and how small a ring they catch. Everything else passes.
    class Absolve : public Analog
    {
    public:
        static constexpr int NB = 16;
        struct Params { bool in = true; double depth = 40.0; int focus = 0; double speed = 50.0, sharp = 50.0, push = 1.0; };   // Sanctum 2: depth below 0 lifts what rings instead; push: how far each ring is moved
        Absolve() { who = 20; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (int b = 0; b < NB; ++b) hz[b] = 180.0 * std::pow (2.0, b / 3.0 * 1.25);
            reset();
        }
        void reset()
        {
            for (auto& d : det) d.reset();
            for (auto& c : cut) c.reset();
            for (int b = 0; b < NB; ++b) { env[b] = 0.0; cutDb[b] = 0.0; }
            ctl = 0;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            const double sp = p.speed / 100.0;
            attC = onePoleCoef (0.03 - 0.027 * sp, rate);
            relC = onePoleCoef (0.25 - 0.2 * sp, rate);
            envC = onePoleCoef (0.01, rate);
            if (snapNow) { fade.snap(); update (false); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            double mono = 0.0; int nm = 0;
            for (int c = 0; c < f.n; ++c) if (f.use (c)) { mono += f.x[c]; ++nm; }
            mono /= std::max (1, nm);
            for (int b = 0; b < NB; ++b) { det[b].step(); cut[b].step(); const double v = det[b].process (mono, 0); env[b] += envC * (v * v - env[b]); }
            if (ctl-- <= 0) { ctl = kCtl - 1; update (true); }
            if (mix <= 0.0) return;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                double y = x;
                for (int b = 0; b < NB; ++b) if (cutOn[b]) y = cut[b].process (y, c);
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterCut (int b) const { return b >= 0 && b < NB ? std::abs (cutDb[b]) : 0.0; }
        double inMix() const { return fade.mix; }
        double work() const { double m = 0.0; for (double c : cutDb) m = std::max (m, std::abs (c)); return std::min (1.0, m / 14.0); }
    private:
        void update (bool ramp)
        {
            const double sh = prm.sharp / 100.0, depth = prm.depth / 100.0;
            const double margin = 6.0 - 4.0 * sh;   // the ring must stand this far above its neighbours
            static const int lo[4] = { 0, 0, 4, 10 }, hi[4] = { 15, 6, 11, 15 };
            const int f0 = lo[std::clamp (prm.focus, 0, 3)], f1 = hi[std::clamp (prm.focus, 0, 3)];
            double db[NB];
            for (int b = 0; b < NB; ++b) db[b] = 10.0 * std::log10 (env[b] + 1.0e-14);
            for (int b = 0; b < NB; ++b)
            {
                double nsum = 0.0; int nn = 0;
                for (int k = -2; k <= 2; ++k) { const int j = b + k; if (k == 0 || j < 0 || j >= NB) continue; nsum += db[j]; ++nn; }
                const double excess = db[b] - nsum / std::max (1, nn) - margin;
                double want = (b >= f0 && b <= f1 && db[b] > -70.0) ? std::clamp (excess * prm.push, 0.0, 14.0) * depth : 0.0;
                if (want < 0.0) want = std::max (want, -12.0);
                cutDb[b] += (std::abs (want) > std::abs (cutDb[b]) ? attC : relC) * kCtl * (want - cutDb[b]);
                cutOn[b] = std::abs (cutDb[b]) > 0.01;
                const double fb = hz[b] * mul ((uint32_t) b + 10u);
                det[b].set (Svf::bandpass, fb, 4.0, 0.0, rate, ramp);
                cut[b].set (Svf::bell, fb, 2.0 + 6.0 * sh, -cutDb[b], rate, ramp);
            }
        }
        double rate = 48000.0, hz[NB] {}, env[NB] {}, cutDb[NB] {}, attC = 0.01, relC = 0.001, envC = 0.01;
        bool cutOn[NB] {};
        Params prm; InFade fade; Svf det[NB], cut[NB];
        int ctl = 0;
    };

    //==========================================================================
    // PILGRIM: distance. The kit's distance stage (SkDistance.h: quieter by 2.5 dB a doubling, the air closing in, a room
    // and an echo rising), with Air (more or less of the air's dulling than the curve gives) and Side (where the pilgrim
    // stands, left to right). WANDER: the pilgrim walks. Distance and place drift on their own, slowly, so a static sound
    // comes and goes like someone moving about a hall.
    class Pilgrim : public Analog
    {
    public:
        struct Params { bool in = true; double distance = 20.0, air = 50.0, wander = 0.0, side = 0.0; };
        Pilgrim() { who = 21; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            stage.prepare (r);
            walk.prepare (r, 0x8501u, 0.08); sway.prepare (r, 0x8511u, 0.06);
            gSide.prepare (r, 0.1); gAir.prepare (r, 0.1);
            reset();
        }
        void reset() { stage.reset(); airF.reset(); dry = Frame(); ctl = 0; wNow = sNow = 0.0; }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gSide.t = p.side / 100.0; gAir.t = (p.air - 50.0) / 50.0;
            if (snapNow) { gSide.snap (gSide.t); gAir.snap (gAir.t); fade.snap(); update (false); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            gSide.next(); gAir.next();
            if (ctl-- <= 0) { ctl = kCtl - 1; update (true); }
            airF.step();
            const double wd = prm.wander / 100.0;
            wNow = wd * walk.tick(); sNow = wd * sway.tick();
            const double target = std::clamp (prm.distance / 100.0 * mul (1) + 0.3 * wNow, 0.0, 1.0) * mix;
            double x[8];
            for (int c = 0; c < 8; ++c) x[c] = c < f.n ? f.x[c] : 0.0;
            stage.process (x, target);
            for (int c = 0; c < f.n; ++c) if (f.use (c) && std::abs (gAir.v) > 1.0e-3) x[c] = airF.process (x[c], c);
            // where it stands: a balance on each pair
            const double side = std::clamp (gSide.v + 0.5 * sNow, -1.0, 1.0) * mix;
            if (f.n >= 2 && std::abs (side) > 1.0e-4)
            {
                const double gl = std::cos ((side + 1.0) * 0.25 * kPi) * 1.41421356, gr = std::sin ((side + 1.0) * 0.25 * kPi) * 1.41421356;
                static const int pairs[3][2] = { { 0, 1 }, { 4, 5 }, { 6, 7 } };
                for (auto& p : pairs) if (p[1] < f.n) { x[p[0]] *= std::min (1.0, gl); x[p[1]] *= std::min (1.0, gr); }
            }
            for (int c = 0; c < f.n; ++c) f.x[c] = x[c];
        }
        double meterDistance() const { return stage.current(); }
        double meterSide() const { return std::clamp (gSide.v + 0.5 * sNow, -1.0, 1.0); }
        double inMix() const { return fade.mix; }
        double work() const { return 0.0; }
    private:
        void update (bool ramp)
        {
            // Air above 50: a darker distance (a high shelf down), below: the curve's dulling eased (a shelf up)
            airF.set (Svf::highShelf, 4000.0 * mul (2), 0.6, -9.0 * gAir.v * std::max (0.1, stage.current()), rate, ramp);
        }
        double rate = 48000.0, wNow = 0.0, sNow = 0.0;
        Params prm; InFade fade; sk::dist::Stage stage; Drift walk, sway; Glide gSide, gAir; Svf airF; Frame dry;
        int ctl = 0;
    };

    //==========================================================================
    // FLAGELLANT: the compressor that punishes peaks and keeps a record of its penance.
    //  Vow       the threshold                 Penance     the ratio
    //  Omen      the attack                    Absolution  the release
    //  Tithe     the gain after it             Communion   the compressed sound against the dry (parallel)
    //  Veil      a high pass on what it listens to, so the low end does not set off the punishment
    //  Voice     Monk: clean and slow, an RMS ear and a gentle curve. Zealot: fast and grabby, a peak ear, a hard knee and
    //            an odd-harmonic bite that grows with the gain it takes. Heretic: an unstable optical cell, a release that
    //            depends on the program, and a wobble in its hold.
    //  Heresy    what it listens to: Off (level), Width (the difference between left and right: the wide parts are tamed,
    //            the centre left open), Tilt (the spectrum's tilt: dark sound is pushed down, bright sound passes)
    //  Sacrifice the level it takes is measured and given back as even harmonics: the offering becomes the blessing
    //  Confession clears the Guilt
    // GUILT, its memory: whenever it works hard (more than 3 dB), Guilt builds; Guilt slows the release (most of all) and
    // softens the knee, as a circuit heats and sags under load. It fades in quiet passages, slowly, or at once with
    // Confession. The Monk feels little guilt; the Heretic is consumed by it.
    // The engine: a log-domain detector (peak and RMS blended by Voice) with 1/f drift on the threshold and the times;
    // a gain cell with its nonlinearity inside (biased so its colour changes with the gain taken), oversampled; an output
    // transformer that thickens the lows when hit hard; its own supply sag under sustained work (a bloom as it recovers),
    // on top of the rack's rail.
    class Flagellant : public Analog
    {
    public:
        struct Params { bool in = true; double vow = -18.0, penance = 4.0, omen = 10.0, absolution = 150.0, tithe = 0.0, communion = 100.0, veil = 20.0;
                        int voice = 0, heresy = 0; bool sacrifice = false, confession = false; };
        Flagellant() { who = 22; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            drift.prepare (r, 0x8701u, 0.3); wob.prepare (r, 0x8711u, 4.0); timeDrift.prepare (r, 0x8721u, 0.2);
            for (auto& i : iron) i.prepare (r, 100.0, 0.35);
            gTithe.prepare (r, 0.05); gComm.prepare (r, 0.05); gVow.prepare (r, 0.05); gPen.prepare (r, 0.05);
            rmsC = onePoleCoef (0.015, r);
            tiltC = onePoleCoef (0.08, r);
            sagUp = onePoleCoef (1.5, r); sagDown = onePoleCoef (0.6, r);
            guiltQuiet = 1.0 / (25.0 * r); guiltConfess = 1.0 / (1.2 * r);
            for (auto& d : dc) d.prepare (r, 8.0);
            reset();
        }
        void reset()
        {
            veil.reset(); tiltLo.reset(); tiltHi.reset(); os.reset(); osRef.reset();
            for (auto& a : adaa) a.reset();
            for (auto& i : iron) i.reset();
            for (auto& d : dc) d.reset();
            for (auto& a : sacA) a.reset();
            env = 0.0; ms = 0.0; lo2 = hi2 = 0.0; gr = 0.0; meter = 0.0; held = 0.0; ownSag = 0.0; guilt = 0.0; confessing = 0; ctl = 0; candle = 0.0;
            lastConfess = false;
        }
        void set (const Params& p, bool snapNow = false)
        {
            if (p.confession && ! lastConfess) confessing = (int) (1.2 * rate);   // the button pressed: confess
            lastConfess = p.confession;
            prm = p; fade.set (p.in);
            gTithe.t = dbToLin (p.tithe); gComm.t = p.communion / 100.0; gVow.t = p.vow; gPen.t = p.penance;
            if (snapNow) { gTithe.snap (gTithe.t); gComm.snap (gComm.t); gVow.snap (gVow.t); gPen.snap (gPen.t); fade.snap(); update(); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            gTithe.next(); gComm.next(); gVow.next(); gPen.next();
            if (ctl-- <= 0) { ctl = kCtl - 1; update(); }
            veil.step(); tiltLo.step(); tiltHi.step();
            const int v = std::clamp (prm.voice, 0, 2);
            static const double peakMix[3] = { 0.15, 0.9, 0.5 }, kneeV[3] = { 8.0, 1.5, 5.0 }, guiltRate[3] = { 0.4, 1.0, 1.8 }, guiltDepth[3] = { 0.6, 1.0, 2.2 };

            // the ear
            double pk = 0.0, sumL = 0.0, sumR = 0.0, lo = 0.0, hi = 0.0;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double s = veil.process (f.x[c], c);
                pk = std::max (pk, std::abs (s));
                if (c == 0) sumL = s; else if (c == 1) sumR = s;
                if (prm.heresy == 2) { const double l = tiltLo.process (s, c), h = tiltHi.process (s, c); lo += l * l; hi += h * h; }
            }
            if (prm.heresy == 1 && f.n >= 2) pk = std::abs (sumL - sumR) * 0.707 * 1.41;   // the width: the side, read like a peak
            ms += rmsC * (pk * pk - ms);
            const double rms = std::sqrt (std::max (0.0, ms)) * 1.41;
            const double lev = peakMix[v] * pk + (1.0 - peakMix[v]) * rms;
            double levDb = linToDb (lev + 1.0e-9);
            if (prm.heresy == 2)
            {
                lo2 += tiltC * (lo - lo2); hi2 += tiltC * (hi - hi2);
                const double tilt = 10.0 * std::log10 ((lo2 + 1.0e-12) / (hi2 + 1.0e-12));   // dark: positive
                levDb += 0.5 * std::clamp (tilt - 6.0, -12.0, 12.0);
            }

            // the gain computer: Vow, Penance, a knee shaped by the Voice and softened by Guilt
            const double thr = gVow.v + 0.35 * dr() * driftV + 20.0 * tol (1);
            const double ratio = std::max (1.0, gPen.v * mul (2));
            const double knee = kneeV[v] + 6.0 * guilt;
            const double over = levDb - thr;
            double want;
            if (2.0 * over < -knee) want = 0.0;
            else if (2.0 * over > knee) want = over * (1.0 - 1.0 / ratio);
            else { const double t = over + knee * 0.5; want = (1.0 - 1.0 / ratio) * t * t / (2.0 * knee); }
            if (v == 1) want *= 1.15;   // the zealot pushes past its vow

            // ballistics: Omen and Absolution, Guilt slowing the release, the Heretic's release following the program
            if (want > gr) { gr += aC * (want - gr); held = std::min (1.0, held + 1.0 / (0.6 * rate)); }
            else
            {
                double rc = rC / (1.0 + guiltDepth[v] * guilt);
                if (v == 2) rc *= 0.4 + 0.6 * (1.0 - held);
                gr += rc * (want - gr);
                held = std::max (0.0, held - 1.0 / (2.5 * rate));
            }
            // guilt: builds under hard work, fades in quiet, cleared by confession
            if (confessing > 0) { --confessing; guilt = std::max (0.0, guilt - guiltConfess * 1.5); }
            else if (gr > 3.0) guilt = std::min (1.0, guilt + guiltRate[v] * (gr - 3.0) / 12.0 / (40.0 * rate));
            else if (levDb < -50.0) guilt = std::max (0.0, guilt - guiltQuiet);
            // its own supply: sags under sustained work
            const double load = std::min (1.0, gr / 12.0);
            ownSag += (load > ownSag ? sagUp : sagDown) * (load - ownSag);
            const double s = std::min (1.0, ownSag + sag());
            double grNow = gr;
            if (v == 2) grNow *= 1.0 + (0.06 + 0.12 * guilt) * wob.tick() * std::min (1.0, gr / 6.0);   // the heretic's unsteady hold
            meter = grNow;
            candle += 0.01 * ((gr > 0.5 ? 1.0 : 0.0) - candle);
            const double g = dbToLin (-grNow - 0.5 * s);
            const double norm = std::min (1.0, grNow / 15.0);
            static const double biasV[3] = { 0.02, 0.0, 0.12 }, driveV[3] = { 0.15, 0.6, 0.35 };
            const double bias = biasV[v] + 0.1 * norm, cellK = 1.0 + (driveV[v] + 0.5 * s) * (1.0 + 2.0 * norm);
            if (mix <= 0.0) return;
            const double tithe = gTithe.v, comm = gComm.v;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                const double cm = mul (60u + (uint32_t) c);
                // the gain cell, its curve inside (biased with the gain taken), oversampled
                const double tb = std::tanh (bias), lb = Sat::logCosh (bias), nb = 1.0 / (1.0 - tb * tb);
                const double h = 2.5 / (cellK * cm);
                double y = h * os.run (c, x * g / h, [this, c, bias, tb, lb, nb] (double u)
                {
                    return nb * adaa[c].run (u, [bias, tb] (double q) { return std::tanh (q + bias) - tb; },
                                                [bias, tb, lb] (double q) { return Sat::logCosh (q + bias) - lb - tb * q; });
                });
                // the sacrifice: what was taken returns as even harmonics
                if (prm.sacrifice)
                {
                    const double taken = std::min (1.0, (1.0 - g) * 1.5);
                    const double e = 1.4 * y;
                    const double even = sacA[c].run (e, [] (double q) { return std::tanh (q + 0.5) - std::tanh (0.5) - q * (1.0 - std::tanh (0.5) * std::tanh (0.5)); },
                                                        [] (double q) { const double t5 = std::tanh (0.5); return Sat::logCosh (q + 0.5) - Sat::logCosh (0.5) - t5 * q - 0.5 * q * q * (1.0 - t5 * t5); });
                    y += 0.9 * taken * even;
                }
                y = dc[c].run (y);
                y *= tithe;
                y = iron[c].process (y, 1.0 + 2.5 * norm, s);   // the transformer: hit hard, the lows thicken
                // the clean side goes through the same oversampler (it delays the sound about 3 samples), so Communion under 100 % does not comb the highs
                const double d = comm < 1.0 ? osRef.run (c, x, [] (double u) { return u; }) : x;
                y = d + comm * (y - d);
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterGrDb() const { return meter; }
        double meterGuilt() const { return guilt; }
        double meterCandle() const { return candle; }
        bool meterConfessing() const { return confessing > 0; }
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, gr / 12.0); }
    private:
        void update()
        {
            driftV = drift.tick (kCtl);
            const double td = 1.0 + 0.05 * dr() * timeDrift.tick (kCtl);
            const int v = std::clamp (prm.voice, 0, 2);
            static const double attMul[3] = { 2.0, 0.3, 1.2 }, relMul[3] = { 1.4, 0.7, 1.0 };
            aC = onePoleCoef (std::max (0.05, prm.omen * attMul[v]) * 0.001 * mul (3) * td, rate);
            rC = onePoleCoef (prm.absolution * relMul[v] * 0.001 * mul (4) * td * (1.0 + 0.15 * ownSag), rate);
            veil.set (Svf::highpass, prm.veil * mul (5), 0.6, 0.0, rate);
            tiltLo.set (Svf::lowpass, 400.0, 0.6, 0.0, rate);
            tiltHi.set (Svf::highpass, 3000.0, 0.6, 0.0, rate);
        }
        double rate = 48000.0, env = 0.0, ms = 0.0, lo2 = 0.0, hi2 = 0.0, gr = 0.0, meter = 0.0, held = 0.0, ownSag = 0.0, guilt = 0.0, candle = 0.0;
        double rmsC = 0.001, tiltC = 0.001, aC = 0.01, rC = 0.001, sagUp = 0.0001, sagDown = 0.0001, guiltQuiet = 1.0e-6, guiltConfess = 1.0e-5, driftV = 0.0;
        int confessing = 0, ctl = 0;
        bool lastConfess = false;
        Params prm; InFade fade; Drift drift, wob, timeDrift; Svf veil, tiltLo, tiltHi; Os2 os; Adaa adaa[kMaxCh], sacA[kMaxCh]; Iron iron[kMaxCh]; Dc dc[kMaxCh]; Os2 osRef;
        Glide gTithe, gComm, gVow, gPen;
    };
}
