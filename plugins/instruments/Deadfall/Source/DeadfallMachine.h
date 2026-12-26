#pragma once

// Deadfall's machine: a weight hanging on a spring, struck by a hammer, braked and shoved by magnets, over a floor it can
// land on. Plain C++ (no JUCE). One Machine is one voice; the echo and the yard are shared (DeadfallDsp.h).
//
// The weight's position is worked out several times per sample from the forces on it, so the sound follows from the motion:
//  - x is the position (down is +, 0 at rest), v its speed; the heard low note is v / w0. One to three weights hang in a chain.
//  - the spring hardens as it stretches, and is tight for a moment after the hit (Drop, Settle): that is the kick's fall in pitch
//  - the hammer is a mass with a Hertz contact (Hammer sets how stiff its face is, Heft its mass)
//  - Growl is a magnet on the weight: 0 pushed from below, 1 between two, 2 switched on and off, 3 torn in two (a double well)
//  - Fall: the top magnet holds the weight and drops it so that it lands on the beat, to the sample
//  - what hangs (iron, bell, bone, glass) and what lies below (stone, water, plate, drum) are banks of tuned modes the contacts ring
// Ported from the browser preview's engine and checked against it sample by sample (tests/reference.sh).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace dfl
{
    constexpr double kPi = 3.14159265358979323846, kTau = 2.0 * kPi;
    constexpr double kFar = 1.0e9;   // a floor out of reach

    enum Body { iron = 0, bell, bone, glass };
    enum Ground { stone = 0, water, plate, skin };
    enum Fall { fallHum = 0, fallHoist, fallClunk, fallTumble };
    enum Mode { swinging = 0, held, falling, grabbed };

    // the settings of the machine, in the model's own units
    struct Pars
    {
        double decay = 0.5, drop = 12.0, settle = 0.03, stiff = 0.3, hard = 0.55, heft = 0.3;
        double click = 0.5, frame = 0.3, rubble = 0.6, twang = 0.3, growl = 0.0, hold = 0.0, drive = 1.2, fold = 0.0, clip = 0.0;
        double floorAt = kFar;       // where the floor is, in x
        double beat = 0.577;         // seconds from the note to the landing
        double vary = 0.0;           // how much one hit differs from the next
        int growlKind = 0, stack = 1, body = iron, ground = stone, fallKind = fallHum;
        bool fall = false, catchIt = true;
    };

    // a bank of decaying sines. Worked out in pairs (the compiler does both at once), and asleep while it is silent.
    template <int M>
    struct Bank
    {
        static_assert (M % 2 == 0, "pairs");
        double g[M] {}, a1[M] {}, a2[M] {}, y1[M] {}, y2[M] {}, k[M] {};
        int n = 0, look = 0; bool on = false;
        Bank() { for (auto& q : k) q = 1.0; }
        void set (int i, double f, double t60, double gain, double fs)
        {
            if (f > fs * 0.45) { g[i] = a1[i] = a2[i] = 0.0; return; }
            const double r = std::pow (10.0, -3.0 / (t60 * fs));
            a1[i] = 2.0 * r * std::cos (kTau * f / fs); a2[i] = -r * r; g[i] = gain * std::sin (kTau * f / fs);
        }
        void clear() { for (int i = 0; i < M; ++i) y1[i] = y2[i] = 0.0; on = false; }
        // sum of the modes; side gains the even ones minus the odd ones (for width)
        inline double run (double x, double& side)
        {
            if (! on) { if (x == 0.0) return 0.0; on = true; look = 0; }
            double e = 0.0, o = 0.0;
            for (int i = 0; i < n; i += 2)
            {
                const double p = g[i] * k[i] * x + a1[i] * y1[i] + a2[i] * y2[i], q = g[i + 1] * k[i + 1] * x + a1[i + 1] * y1[i + 1] + a2[i + 1] * y2[i + 1];
                y2[i] = y1[i]; y2[i + 1] = y1[i + 1]; y1[i] = p; y1[i + 1] = q; e += p; o += q;
            }
            if (++look >= 512)
            {
                look = 0; double top = 0.0; for (int i = 0; i < n; ++i) top = std::max (top, std::max (std::abs (y1[i]), std::abs (y2[i])));
                if (top < 1.0e-8 && x == 0.0) clear();
            }
            side += e - o;
            return e + o;
        }
        inline double run (double x) { double s = 0.0; return run (x, s); }
    };

    // one chip of stone, drop of water or splinter of glass: a short sine, its pitch rising for a drop
    struct Grain
    {
        double at = 0.0;               // the machine's time when it starts
        double c = 0.0, s = 0.0, rc = 0.0, rs = 0.0, dc = 1.0, ds = 0.0, env = 0.0, fall = 0.0;
        double f = 0.0, up = 0.0, a = 0.0, d = 0.0;
        float pan = 0.0f, rear = 0.0f;
        int left = -1;                 // samples still to go once it sounds; -1 = not started
    };

    // what a voice gives for one sample
    struct Frame { double mid = 0.0, side = 0.0, rear = 0.0; };

    // something the window wants to know about
    struct Happening { int kind = 0; double value = 0.0; };   // 0 struck, 2 hit the floor, 3 let go

    class Machine
    {
    public:
        static constexpr int kGrains = 320, kEv = 8;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            os = sr <= 50000.0 ? 4 : sr <= 100000.0 ? 2 : 1;
            fs = sr * os; h = 1.0 / fs;
            static const double qi[6] = { 1, 1.62, 2.41, 3.37, 4.7, 6.3 };
            static const double qs[8] = { 96, 143, 221, 318, 467, 690, 1040, 1530 };
            static const double qw[5] = { 118, 187, 262, 410, 640 };
            ironB.n = 6;  for (int i = 0; i < 6; ++i)  ironB.set (i, 310.0 * qi[i], 0.12 / (1 + 0.3 * i) + 0.03, 1.0 / (1 + i * 0.5), fs);
            slabB.n = 8;  for (int i = 0; i < 8; ++i)  slabB.set (i, qs[i], 0.28 / (1 + 0.35 * i) + 0.03, 1.0 / (1 + 0.25 * i), fs);
            woodB.n = 6;  for (int i = 0; i < 5; ++i)  woodB.set (i, qw[i], 0.16 / (1 + 0.4 * i) + 0.02, 1.0 / (1 + 0.4 * i), fs);
            coilB.n = 12; for (int i = 0; i < 12; ++i) coilB.set (i, 210.0 * (i + 1) * std::sqrt (1 + 0.011 * (i + 1) * (i + 1)), 0.55 / (1 + 0.16 * i), 1.0 / (1 + 0.35 * i), fs);
            reset();
        }

        void reset()
        {
            ironB.clear(); slabB.clear(); woodB.clear(); coilB.clear(); bodyB.clear(); floorB.clear(); bodyKind = floorKind = -1; tunedTo = 0.0;
            for (auto& q : x) q = 0.0;
            for (auto& q : v) q = 0.0;
            t = 0.0; k = 0; tHit = -9.0; gx = gv = 0.0; gT = 0.0; ground = false; hammer = lift = touch = fired = hopping = hopLock = gate = false; mode = swinging;
            d0 = d1 = s0f = s1f = r0f = hp = hum = humPh = lfo = fmS = fmH = splash = splashLp = resid = lastY = 0.0; coilOn = 0; thunk = false; mend = false;
            fade = 1.0; vin = 1.0; slab = kFar; nGrains = 0; level = 0.0; quiet = 0; awake = false; nEv = 0; w0 = wT = kTau * 49.0;
        }

        // a note strikes the machine (or starts the magnet's lift); seed: the take
        void strike (const Pars& p, double hz, double velocity, std::uint32_t seed)
        {
            N = p.stack; vel = velocity; w0 = wT = kTau * hz; rng = seed ? seed : 1u;
            varyTake (p, seed);
            restAfter = (std::int64_t) (0.1 * fs); restC = std::exp (-h / 0.25);
            tuneBodies (p, true);
            const bool ringing = awake;
            gate = true; awake = true; quiet = 0; level = 1.0;
            if (p.catchIt || mode != swinging || p.fall)
            {
                mend = ringing;  // the machine stops dead: what it was saying fades over a few milliseconds instead of being cut (see mend)
                for (auto& q : x) q = 0.0;
                for (auto& q : v) q = 0.0;
            }
            mode = swinging; lift = hopping = touch = fired = false; fade = 1.0; slab = p.floorAt; grainNo = seed;
            // the clock starts again with every hit, so a hit sounds the same however long the machine has been running
            for (int i = 0; i < nGrains; ++i) grains[i].at -= t;
            gT -= t; t = tHit = 0.0; k = 0;
            note (0, vel);
            if (! p.fall) { swingHammer (p); return; }
            // the drop: the magnet holds for the beat minus the fall, then lets go, so the weight lands on the beat to the sample
            const std::int64_t nB = std::llround (p.beat * fs), nF = std::max<std::int64_t> (8, std::llround (std::min (0.14, p.beat * 0.4) * fs));
            k0 = k; kRel = k + nB - nF; kLand = k + nB; H = 54.5 * (double) nF / fs; acc = accFor (H, nF);
            slab = 0.0; mode = held; hopLock = false; hopN = 0; hum = humPh = 0.0;
            if (p.fallKind == fallTumble)
            {
                const std::int64_t n3 = std::max<std::int64_t> (8, std::llround (std::min (0.16, p.beat * 0.4) * fs));
                kRel = k + 2; kLand = kRel + n3; H = 54.5 * (double) n3 / fs; acc = accFor (H, n3);
                for (auto& q : x) q = -H;
            }
            else if (p.fallKind == fallHoist) { mode = swinging; lift = true; swingHammer (p); slab = kFar; }
            else { for (auto& q : x) q = -H; if (p.fallKind == fallClunk) thunk = true; }
        }

        void release() { gate = false; }
        void slideTo (double hz) { wT = kTau * hz; }                 // the pitch moves there (setGlide) without a new hit
        void setGlide (double seconds) { glideC = seconds > 0.001 ? 1.0 - std::exp (-1.0 / (0.35 * seconds * sr)) : 1.0; }
        void bendTo (double hz) { wT = w0 = kTau * hz; }

        // the hand in the window takes the weight (x), or lets it go
        void grab (double to) { if (mode != grabbed) { mode = grabbed; fired = true; lift = hammer = false; tHit = t - 9.0; } fade = 1.0; hand = to; awake = true; quiet = 0; }
        void letGo() { if (mode == grabbed) { mode = swinging; awake = true; quiet = 0; } }
        void stop() { const double f = w0; reset(); w0 = wT = f; }

        bool isAwake() const { return awake; }
        bool isHeld() const { return gate; }
        double position (int i) const { return x[i]; }
        int  motion() const { return lift ? 4 : mode; }              // Mode, or 4 while it is hoisted
        double height() const { return H; }
        double humLevel() const { return hum; }
        double hz() const { return w0 / kTau; }
        Happening ev[kEv]; int nEv = 0;                              // what happened in this sample (the caller clears it)
        int resets = 0;                                              // how often the guard below had to step in (tests)

        Frame process (const Pars& p)
        {
            Frame out;
            if (! awake) return out;
            if (w0 != wT)
            {
                const double lw = std::log (w0), lt = std::log (wT), nw = lw + (lt - lw) * glideC;
                w0 = std::abs (lt - nw) < 1.0e-5 ? wT : std::exp (nw);
                if (w0 == wT) tuneBodies (p, false);
            }
            if (mode == swinging && ! lift) slab = p.floorAt;

            double gr = 0.0, gSide = 0.0, gRear = 0.0;
            runGrains (gr, gSide, gRear);

            static constexpr double lamT[4] = { 1, 1, 0.618034, 0.445042 };
            const double lam = lamT[N], kk0 = w0 * w0 / (lam * lam), b = p.stiff * 4.0, s0 = 2.25, c = 2.0 * 6.91 / p.decay, iw0 = 1.0 / w0;
            const double hard = std::clamp (p.hard + vHard, 0.0, 1.0);
            const double kHam = w0 * w0 * std::pow (10.0, 1.6 + 3.0 * hard);
            // the magnet's push grows as the gap closes
            const double gA = 0.07, gD = 0.62 - 0.42 * p.growl, gR = p.growl > 0 ? 0.5 + 2.5 * p.growl : 0.0;
            auto wall = [gA, gD] (double u) { const double q = gA / (gA + std::max (0.0, gD - u)); return q * q * q + (u > gD ? (u - gD) * 40.0 : 0.0); };
            const double wall0 = wall (0.0), stiff0 = gR * 3.0 * wall0 / (gA + gD) * (p.growlKind == 1 ? 2.0 : 1.0);
            const double lin = p.growl > 0 && p.growlKind < 2 ? std::max (0.2, 1.0 - stiff0) : 1.0;
            const double fadeC = std::exp (-h / 0.004), sqN = std::sqrt ((double) N);

            for (int o = 0; o < os; ++o)
            {
                const double th = t - tHit;
                double clickIn = 0.0, coilIn = 0.0, fm = 0.0, pay = 1.0;
                if (th < 40.0 * p.settle) pay = std::max (1.0, std::exp2 (p.drop / 6.0 * std::exp (-th / p.settle)));
                if (p.fall && k == kRel && ! fired)
                {
                    fired = true; mode = falling; lift = false;
                    if (hopping) { H = hopH; acc = hopAcc; hopLock = false; touch = false; }
                    for (int i = 0; i < N; ++i) { x[i] = -H; v[i] = 0.0; }
                    slab = 0.0; hammer = false; note (3, 1.0);
                    clickIn = p.fallKind == fallClunk ? 0.35 : 0.9; coilIn = p.fallKind == fallClunk ? 1.6 : 0.5;
                }
                if (lift)   // hoisted: the spring is squeezed and its pitch climbs
                {
                    const double dur = 0.75 * (double) (kRel - k0), q = std::min (1.0, ((double) k - ((double) kRel - std::round (dur))) / std::max (1.0, dur));
                    if (q > 0.0) pay *= std::exp2 (3.4 * q * q);
                }
                if (const double most = 0.3 / (kk0 * h * h); pay > most) pay = std::max (1.0, most);       // (the start of a deep drop on a very high note would outrun the step)
                const double K = kk0 * pay * lin, rest = K * s0;
                double F[3] = { 0, 0, 0 }, T0 = 0.0;
                if (mode == swinging)
                {
                    const double st = x[0] + s0, e = st - s0;
                    T0 = st <= 0.0 ? 0.0 : K * (st + b * e * e * e * (e > 0.0 ? 1.0 : 0.6));
                    if (const double most = 1.5 * std::abs (x[0]) / (h * h); std::abs (T0 - rest) > most) T0 = rest + (T0 > rest ? most : -most);   // (a hard spring thrown far by a high note: never more than brings it back)
                    F[0] -= T0 - rest;
                    for (int i = 1; i < N; ++i) { const double T = K * (x[i] - x[i - 1]); F[i] -= T; F[i - 1] += T; }
                    for (int i = 0; i < N; ++i) F[i] -= c * v[i] * (lift ? 0.25 : 1.0) + 0.006 * std::abs (v[i]) * v[i];
                    if (lift) { const double a = std::abs (v[0]) / (w0 * std::sqrt (pay)); if (a < 0.75) F[0] += 34.0 * v[0] * (1.0 - a / 0.75); }   // the magnet feeds the swing while it hoists
                    if (p.hold > 0.0 && gate && ! p.fall)
                    {
                        const double a = v[0] * iw0;
                        F[0] += w0 * (c * 0.5 + w0 * 0.10) * 2.2 * p.hold * std::tanh (a * 5.0) * (1.0 - std::min (1.6, a * a * 1.4));
                    }
                    if (p.growl > 0.0)
                    {
                        const bool alive = gate && p.hold > 0.0;
                        if (p.growlKind == 3)
                        {
                            const double y = x[0], q = w0 * w0 * p.growl, E3 = alive ? 1.0 : std::exp (-th * 4.0 / p.decay);
                            lfo += w0 * 0.73 * h; if (lfo > kTau) lfo -= kTau;
                            const double f = q * (3.4 * y - 11.0 * y * y * y) + q * 1.5 * E3 * std::sin (lfo);
                            F[0] += f; fm = f * iw0 * iw0 * 2.4;
                        }
                        else if (p.growlKind < 2)
                        {
                            const double y = x[N - 1], q = w0 * w0 * pay * gR, wy = wall (y) - wall0;
                            const double most = 1.2 * std::abs (y) / (h * h);                                             // (the same for the magnet)
                            fm = -wy * gR; F[N - 1] -= std::clamp (q * wy, -most, most);
                            if (p.growlKind == 1) { const double wn = wall (-y) - wall0; F[N - 1] += std::clamp (q * wn, -most, most); fm += wn * gR; }
                        }
                        else
                        {
                            lfo += w0 * 0.5 * h; if (lfo > kTau) lfo -= kTau;
                            const double E = alive ? 0.6 : std::exp (-th * 5.0 / p.decay) * (0.3 + 0.7 * vel), sq = std::tanh (6.0 * std::sin (lfo));
                            F[0] += w0 * w0 * p.growl * 1.1 * sq * E; fm = sq * E * 3.0 * p.growl; clickIn += p.growl * 0.02 * E * (1.0 - sq * sq);
                        }
                    }
                }
                else if (mode == falling) for (int i = 0; i < N; ++i) F[i] += acc;

                double fh = 0.0;
                if (hammer)
                {
                    const double pen = hx - x[0];
                    if (pen > 0.0)
                    {
                        const double sq = std::sqrt (pen), kc = std::min (kHam, kStable / (h * h * sq * (1.0 + 1.0 / p.heft)));   // (a stiff face on a high note would outrun the step)
                        fh = std::max (0.0, kc * pen * sq * (1.0 + 0.15 * iw0 * std::max (-2.0 * w0, hv - v[0])));
                    }
                    hv -= fh / p.heft * h; hx += hv * h; F[0] += fh;
                    if (hx < x[0] - 0.5 || th > 0.05) hammer = false;
                }

                double ff = 0.0;
                const bool drop = mode == falling;
                const double pen = (mode == held || mode == grabbed) ? 0.0 : x[N - 1] - slab;
                if (pen > 0.0)
                {
                    const double vl = v[N - 1], sq = std::sqrt (pen);
                    if (! touch) vin = std::max (1.0, std::abs (vl));
                    ff = std::min (w0 * w0 * 3000.0, kStable / (h * h * sq)) * pen * sq * (1.0 + std::max (-0.95, (drop ? 6.0 : 1.2) * vl / vin));
                    ff = std::min (ff, (pen + 2.0 * std::max (0.0, vl) * h) / (h * h));                           // (never more than throws it back: struck while it already lies on the floor, vin is next to nothing)
                    F[N - 1] -= ff;
                    if (! touch) { land (p, std::abs (vl) * iw0, drop); touch = true; }
                    if (drop) gv += ff * h * (p.ground == water ? 0.55 : 1.0);
                }
                else touch = false;

                if (mode == held) {}
                else if (mode == grabbed) for (int i = 0; i < N; ++i) { const double a = (hand - x[i]) * 60.0; v[i] += (a - v[i]) * 0.001; x[i] += v[i] * h; }
                else for (int i = 0; i < N; ++i) { v[i] += F[i] * h; x[i] += v[i] * h; }
                if (drop)
                {
                    for (int i = 0; i < N - 1; ++i) { x[i] = std::min (x[i], x[N - 1]); if (x[i] == x[N - 1]) v[i] = v[N - 1]; }   // the irons above stop on the one below
                    if (k > kLand + restAfter) { acc *= restC; for (int i = 0; i < N; ++i) v[i] *= restC; }                          // it has landed: the magnet stops pulling, and it lies still
                }

                if (ground)   // the ground's own answer to a landing: one deep note
                {
                    const double u = (t - gT) / (p.settle * 2.2), gp = u < 40.0 ? std::exp2 (p.drop * 0.7 / 6.0 * std::exp (-u)) : 1.0;
                    gv += (-w0 * w0 * gp * gx - c * gv) * h; gx += gv * h;
                }
                double nv = 0.0; for (int i = 0; i < N; ++i) nv += v[i];
                nv *= iw0 / sqN;
                if (mode == held || mode == falling) fade *= fadeC;
                const double hn = fh * h * iw0, sn = ff * h * iw0;
                if (thunk) { clickIn += 40.0; coilIn += 0.8; thunk = false; }

                const double iIn = hn * 0.9 + sn * 0.05 + clickIn * 0.02, sIn = std::min (sn, 0.05) * (drop ? 1.2 : 1.0);
                const double wIn = mode != swinging ? clickIn * 0.02 : std::clamp ((T0 - rest) * h * iw0 * 0.35 * 0.35, -0.05, 0.05);
                const double cIn = coilIn * 0.05 + (p.fall && p.fallKind == fallClunk ? sn * 0.1 : 0.0);
                double side = 0.0, bg = 0.0, pg = 0.0, cg = 0.0;
                if (bodyB.n > 0) bg = bodyB.run (hn * 0.9 + std::min (sn, 0.05) * (drop ? 0.9 : 0.35) + clickIn * 0.012, sideB = 0.0);
                if (floorB.n > 0) pg = floorB.run (sIn, sideF = 0.0);
                const double ig = ironB.run (iIn), sg = slabB.run (sIn), fg = woodB.run (wIn);
                if (cIn != 0.0) coilOn = (int) (fs * 1.5);
                if (coilOn > 0) { --coilOn; cg = coilB.run (cIn); }

                // the magnet's hum: an iron core driven by current, in tune with the note, louder and brighter as it charges
                double hm = 0.0;
                if (p.fall && p.fallKind == fallHum)
                {
                    const double a = mode == held ? 1.0 - (double) (kRel - k) / (double) std::max<std::int64_t> (1, kRel - k0) : 0.0;
                    hum += ((mode == held ? 0.10 + 0.6 * a * a : 0.0) - hum) * (mode == held ? 0.002 : 0.02);
                    if (hum > 1.0e-7)
                    {
                        humPh += w0 * 2.0 * h;
                        hm = hum * std::tanh ((1.0 + 9.0 * hum) * (std::sin (humPh) + 0.35 * std::sin (humPh * 2.0 + 0.4) + 0.25 * std::sin (humPh * 3.003)));
                    }
                }

                static constexpr double bodyMix[4] = { 0, 0.24, 1.0, 0.2 }, floorMix[4] = { 1, 0.12, 0.35, 0.2 };
                const double pk = p.ground > water ? (p.ground == plate ? 0.42 : 0.5) * (drop ? 1.5 : 1.0) : 0.0;
                double y = 0.75 * (lift ? nv / std::sqrt (pay) * 0.8 : nv) * fade + p.click * 0.28 * ig * (p.body ? 0.35 : 1.0) + bodyMix[p.body] * bg
                         + 0.45 * (drop ? 4.0 : 1.0) * sg * floorMix[p.ground] + pk * pg + p.frame * 0.3 * fg + gr * 3.0 + 2.6 * gx + p.twang * 1.6 * cg + 0.6 * hm;
                fmS += (fm - fmS) * 0.12; fmH += (fmS - fmH) * 0.004;
                if (std::abs (fmS) + std::abs (fmH) > 1.0e-9) y += 0.34 * std::tanh (fmS - fmH);
                if (p.fold > 0.0) { const double z = y * (0.6 + 6.4 * p.fold * p.fold); y += (0.95 * std::sin (kTau * 0.25 * z) - y) * std::min (1.0, p.fold * 5.0); }   // folded back on itself: the louder, the more folds
                y = std::tanh (y * p.drive);
                if (p.clip > 0.0) y += (std::clamp (y * (1.0 + 7.0 * p.clip * p.clip), -0.92, 0.92) - y) * std::min (1.0, p.clip * 8.0);                                // cut flat
                if (mend) { resid = lastY - y; mend = false; }          // only what the catch took away is faded out: the bodies ring on by themselves
                lastY = y + resid; y = lastY; resid *= residC;
                d0 += 0.45 * (y - d0); d1 += 0.45 * (d0 - d1);
                side = 0.4 * (bodyMix[p.body] * sideB + pk * sideF) + gSide * 3.0;
                s0f += 0.45 * (std::tanh (side * p.drive) - s0f); s1f += 0.45 * (s0f - s1f);
                r0f += 0.45 * (std::tanh (gRear * 3.0 * p.drive) - r0f);
                t += h; ++k;
            }

            hp += (d1 - hp) * (kTau * 18.0 / sr);
            out.mid = d1 - hp; out.side = s1f; out.rear = r0f;
            if (splash > 0.002)   // the splash's hiss
            {
                const double w = U() * 2.0 - 1.0; splashLp += (w - splashLp) * (0.08 + 0.3 * splash);
                const double q = (w - splashLp) * splash * splash * 0.16;
                out.mid += q; out.side += q * (splashLp > 0.0 ? 0.6 : -0.6); out.rear += q * 0.7; splash *= 1.0 - 1.0 / (0.09 * sr);
            }

            if (! (std::isfinite (d1) && std::isfinite (x[0]) && std::isfinite (gx))) { ++resets; const double f = wT; reset(); w0 = wT = f; return {}; }
            // asleep once it has been silent for a while and nothing is about to happen
            level = std::max (std::abs (out.mid) + std::abs (out.side), level * 0.9995);
            const bool waiting = mode == held || mode == grabbed || lift || (p.fall && ! fired) || (gate && p.hold > 0.0) || nGrains > 0;
            if (level > 2.0e-6 || waiting) quiet = 0;
            else if (++quiet > (int) (0.1 * sr)) { awake = false; gate = false; lastY = resid = 0.0; ironB.clear(); slabB.clear(); woodB.clear(); coilB.clear(); bodyB.clear(); floorB.clear(); }
            return out;
        }

    private:
        static constexpr double kStable = 0.9;   // stiffness x step squared a contact may reach

        double accFor (double height, std::int64_t n) const { return 2.0 * height / ((double) n * (double) (n + 1) * h * h); }
        void note (int kind, double value) { if (nEv < kEv) ev[nEv++] = { kind, value }; }
        double U() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng / 4294967296.0; }

        void swingHammer (const Pars& p)
        {
            hammer = true; hx = x[0] - 0.02;
            hv = v[0] + w0 * std::exp2 (p.drop / 12.0 * 0.8) * (1.0 + p.heft) / p.heft * 0.62 * (0.12 + 0.88 * vel) * vSpeed;
        }

        // Vary: each take strikes a little harder or softer, with a slightly different face, in a slightly different place
        void varyTake (const Pars& p, std::uint32_t seed)
        {
            std::uint32_t s = (seed ? seed : 1u) * 0x9E3779B1u ^ 0x5bd1e995u;
            auto r = [&s] { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s / 2147483648.0 - 1.0; };
            const double a = p.vary;
            vSpeed = 1.0 + 0.16 * a * r(); vHard = 0.12 * a * r();
            for (int i = 0; i < 6; ++i) ironB.k[i] = 1.0 + 0.6 * a * r();
            for (int i = 0; i < 8; ++i) slabB.k[i] = 1.0 + 0.6 * a * r();
            for (int i = 0; i < 14; ++i) { bodyB.k[i] = 1.0 + 0.6 * a * r(); floorB.k[i] = 1.0 + 0.6 * a * r(); }
        }

        // the bell and the drum skin follow the note; the rest are what they are
        void tuneBodies (const Pars& p, bool struck)
        {
            const double n = wT / kTau;
            if (p.body == bodyKind && p.ground == floorKind && n == tunedTo) return;
            if (! struck && ! (p.body == bell || p.ground == skin)) { tunedTo = n; return; }
            tunedTo = n;
            double f = n; while (f < 150.0) f *= 2.0;
            static const double bellT[14][3] = { { .5, 1, 1 }, { 1, .8, .8 }, { 1.183, .75, .6 }, { 1.506, .4, .45 }, { 2, 1, .42 }, { 2.514, .5, .3 }, { 2.662, .45, .28 }, { 3.011, .5, .22 }, { 4.166, .4, .14 }, { 5.43, .3, .09 }, { 6.79, .3, .07 }, { 8.21, .25, .05 }, { 10.9, .2, .035 }, { 13.6, .15, .025 } };
            static const double boneT[6][3] = { { 236, .9, .07 }, { 418, 1, .05 }, { 873, .8, .035 }, { 1342, .7, .026 }, { 2110, .5, .018 }, { 3180, .35, .012 } };
            static const double glassT[7][3] = { { 1520, .6, .5 }, { 2310, .8, .42 }, { 3470, .9, .36 }, { 4180, .5, .3 }, { 5630, .7, .24 }, { 7240, .5, .18 }, { 9100, .4, .12 } };
            static const double plateT[14][3] = { { 88, 1, 1.9 }, { 131, .8, 1.7 }, { 203, .9, 1.6 }, { 287, .7, 1.5 }, { 391, .8, 1.35 }, { 523, .6, 1.2 }, { 702, .7, 1.05 }, { 911, .5, .9 }, { 1190, .55, .8 }, { 1523, .4, .66 }, { 1987, .4, .55 }, { 2630, .3, .42 }, { 3410, .25, .32 }, { 4520, .2, .22 } };
            static const double skinT[8][3] = { { 1, 1, .55 }, { 1.593, .8, .34 }, { 2.136, .55, .24 }, { 2.295, .5, .22 }, { 2.653, .4, .17 }, { 2.917, .35, .15 }, { 3.5, .25, .1 }, { 4.06, .2, .08 } };
            if (p.body != bodyKind || p.body == bell)
            {
                if (p.body != bodyKind) bodyB.clear();   // (the same bell at a new note keeps ringing)
                bodyB.n = p.body == bell ? 14 : p.body == bone ? 6 : p.body == glass ? 8 : 0;
                const double bf = f < 260.0 ? 2.0 * f : f;
                for (int i = 0; i < bodyB.n; ++i)
                    if (i == 7 && p.body == glass) bodyB.set (i, 1.0e9, 1.0, 0.0, fs); else
                    p.body == bell ? bodyB.set (i, bf * bellT[i][0], 4.2 * bellT[i][2], bellT[i][1], fs)
                  : p.body == bone ? bodyB.set (i, boneT[i][0], boneT[i][2], boneT[i][1], fs) : bodyB.set (i, glassT[i][0], glassT[i][2], glassT[i][1], fs);
                bodyKind = p.body;
            }
            if (p.ground != floorKind || p.ground == skin)
            {
                if (p.ground != floorKind) floorB.clear();
                floorB.n = p.ground == plate ? 14 : p.ground == skin ? 8 : 0;
                for (int i = 0; i < floorB.n; ++i)
                    p.ground == plate ? floorB.set (i, plateT[i][0], plateT[i][2], plateT[i][1], fs) : floorB.set (i, f / (f > 260.0 ? 2.0 : 1.0) * skinT[i][0], skinT[i][2] * 1.3, skinT[i][1], fs);
                floorKind = p.ground;
            }
        }

        // the first moment of a landing: the chips, drops and splinters it throws, and the next hop of a tumble
        void land (const Pars& p, double imp, bool drop)
        {
            if (imp > 0.02) note (2, imp);
            if (p.rubble > 0.0 && imp > 0.25)
            {
                const int ng = (int) (p.rubble * imp * (drop ? 60.0 : 7.0));
                for (int q = 0; q < ng; ++q)
                {
                    const double dt = -std::log (1.0 - U()) * (drop ? 0.22 : 0.03), f = 500.0 * std::exp2 (3.2 * U()), u = U();
                    grain (0.004 + dt, f, 0.0, 0.035 * std::min (imp, 2.0) * u * u * std::exp (-dt * 3.0) * (drop ? 2.2 : 1.0), 0.004 + 0.02 * U());
                }
            }
            if (p.ground == water && imp > 0.03)
            {
                const int n = std::min (26, (int) (3.0 + imp * (drop ? 34.0 : 9.0)));
                for (int q = 0; q < n; ++q)
                {
                    const double d = std::pow (U(), 0.7) * (drop ? 0.5 : 0.16), f = 260.0 * std::exp2 (2.7 * U()), up = 4.0 + 14.0 * U();
                    grain (0.006 + d, f, up, 0.055 * std::min (1.3, 0.3 + imp) * (1.0 - d * 1.4) * (0.3 + U()), 0.012 + 16.0 / f * 0.7);
                }
                splash = std::min (1.2, 0.25 + imp);
            }
            if (p.body == glass && imp > 0.3 && p.rubble > 0.0)
                for (int q = 0; q < (drop ? 46 : 8); ++q)
                {
                    const double u = U(), d = u * u * (drop ? 0.7 : 0.15), f = 2400.0 * std::exp2 (1.9 * U());
                    const double a = 0.02 * p.rubble * std::min (1.4, imp) * U();
                    grain (0.002 + d, f, 0.0, a, 0.02 + 0.05 * U());
                }
            if (drop && (! ground || gT < tHit)) { gT = t; ground = true; }
            if (drop && p.fallKind == fallTumble && ! hopLock && hopN < 7)   // the magnet snatches the weight up again, each time sooner and lower
            {
                const std::int64_t d = std::max<std::int64_t> (64, std::llround (p.beat * fs * 0.5 * std::pow (0.74, hopN)));
                ++hopN; hopLock = true;
                const std::int64_t nF = std::max<std::int64_t> (48, std::llround ((double) d * 0.42));
                kLand = k + d; kRel = k + d - nF;
                hopH = 54.5 * std::pow (0.86, hopN) * (double) nF / fs; hopAcc = accFor (hopH, nF); fired = false; hopping = true;
            }
        }

        void grain (double after, double f, double up, double a, double d)
        {
            if (nGrains >= kGrains || f > sr * 0.42) return;
            auto& q = grains[nGrains++];
            const std::uint32_t hsh = (std::uint32_t) (++grainNo) * 2654435769u;   // (its own numbers: the takes' random stream stays the engine's)
            q = {}; q.at = t + after; q.f = f; q.up = up; q.a = a; q.d = d;
            q.pan = (float) (hsh >> 16) / 32768.0f - 1.0f; q.rear = (float) (hsh & 0xffff) / 65536.0f;
        }

        void runGrains (double& mid, double& side, double& rear)
        {
            const double dt = 1.0 / sr;
            for (int i = nGrains - 1; i >= 0; --i)
            {
                auto& q = grains[i];
                if (q.left < 0)
                {
                    const double u = t - q.at;
                    if (u < 0.0) continue;
                    const double ph = kTau * q.f * u * (1.0 + q.up * u), step = kTau * q.f * (dt + q.up * (2.0 * u * dt + dt * dt)), dd = kTau * q.f * q.up * 2.0 * dt * dt;
                    q.c = std::cos (ph); q.s = std::sin (ph); q.rc = std::cos (step); q.rs = std::sin (step); q.dc = std::cos (dd); q.ds = std::sin (dd);
                    q.env = q.a * std::exp (-u / q.d); q.fall = std::exp (-dt / q.d); q.left = (int) ((q.d * 7.0 - u) * sr);
                }
                const double y = q.env * q.s;
                mid += y; side += y * q.pan; rear += y * q.rear;
                q.env *= q.fall;
                const double c = q.c * q.rc - q.s * q.rs, s = q.s * q.rc + q.c * q.rs; q.c = c; q.s = s;
                if (q.up > 0.0) { const double rc = q.rc * q.dc - q.rs * q.ds, rs = q.rs * q.dc + q.rc * q.ds; q.rc = rc; q.rs = rs; }
                if (--q.left < 0) { q = grains[--nGrains]; }
            }
        }

        double sr = 48000.0, fs = 192000.0, h = 1.0 / 192000.0; int os = 4;
        Bank<6> ironB; Bank<8> slabB; Bank<6> woodB; Bank<12> coilB; Bank<14> bodyB, floorB; int bodyKind = -1, floorKind = -1; double tunedTo = 0.0, sideB = 0.0, sideF = 0.0;
        double x[3] {}, v[3] {}; int N = 1;
        double w0 = kTau * 49.0, wT = kTau * 49.0, glideC = 1.0, vel = 1.0;
        double t = 0.0, tHit = -9.0; std::int64_t restAfter = 0, k = 0, k0 = 0, kRel = 0, kLand = 0;
        bool ground = false, hammer = false, lift = false, touch = false, fired = false, hopping = false, hopLock = false, gate = false, thunk = false; int mode = swinging, hopN = 0;
        double restC = 1.0, hx = 0.0, hv = 0.0, slab = kFar, H = 1.0, acc = 0.0, hopH = 0.0, hopAcc = 0.0, hand = 0.0, vin = 1.0, fade = 1.0;
        double gx = 0.0, gv = 0.0, gT = 0.0, hum = 0.0, humPh = 0.0, lfo = 0.0, fmS = 0.0, fmH = 0.0;
        double d0 = 0.0, d1 = 0.0, s0f = 0.0, s1f = 0.0, r0f = 0.0, hp = 0.0, splash = 0.0, splashLp = 0.0, resid = 0.0, lastY = 0.0;
        bool mend = false;
        static constexpr double residC = 0.9965;   // about 1.5 ms at 192 kHz
        int coilOn = 0;
        std::array<Grain, kGrains> grains; int nGrains = 0; std::uint32_t grainNo = 0, rng = 1;
        double vSpeed = 1.0, vHard = 0.0, level = 0.0; int quiet = 0; bool awake = false;
    };
}
