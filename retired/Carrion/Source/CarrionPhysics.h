#pragma once

// Carrion's mechanics: the small physical pieces the bodies are built from (included from CarrionModels.h, after the
// core). Each is a mechanism solved sample by sample; none is shaped noise.
//  - Profile: the height of a rough surface along a path (a fractal profile: every octave of roughness a little less
//    tall than the one above it), read by position.
//  - Tip: a hard tip (a claw, a leg, a scale's edge, a bone end) pressed onto a profile and dragged over it. Upward, it
//    rides the bumps by Hertz contact under its load, lifting off and landing again; along the path, friction is the
//    LuGre bristle model (static friction above kinetic, the Stribeck dip between), against the tip's own springiness.
//    Chatter, squeal and the catch of each ridge come out of the solve.
//  - Clicks: grains in a bed knocking together (sand, grit, earth, crumbs of bone). Each contact is a Hertz pulse whose
//    length comes from the grains' size, stiffness and speed; the sound is its rate of change.
//  - Snaps: thin curved facets (a dry leaf, a plate of chitin) loaded until one buckles through; the energy it lets go
//    strikes its own modes. Their thresholds are spread like a crumpled sheet's.
//  - Fibers: a bundle of fibers sharing a load (tissue, bone lamellae). The weakest breaks, its load moves to the rest,
//    and the break can run on: the avalanches of real fracture come out of it.
//  - Swish: a limb moving through air: the drag force on it (its change is a dipole: the low push) and the vortices it
//    sheds (a Strouhal tone, wider as the flow turns turbulent), set from its speed.
//  - Land: a soft heavy contact (a footpad, a body, a lump of flesh) landing: Hunt-Crossley contact, its length from
//    the mass and the pad's stiffness.

namespace crn
{
    // ---------------------------------------------------------------------------------------------------- Profile
    struct Profile
    {
        static constexpr int kN = 2048;
        float h[kN] {};
        double dx = 1e-4, len = 0.2048;
        // rms: height (m); corr: the size of the largest bumps (m); ridges: a regular ridge spacing (m, 0 none) and its
        // share of the height (wood grain, a file of scale edges)
        void init (Rng& rng, double rms, double corr, double ridges = 0.0, double ridgeShare = 0.0)
        {
            dx = std::max (1e-6, corr / 32.0); len = dx * kN;
            double tmp[kN] {};
            // octaves of value noise, each half the length and (Hurst 0.8) 0.57 times the height of the one above; every
            // octave wraps exactly, so the profile repeats without a seam. The finest is an eighth of the largest bump:
            // anything finer is smaller than a claw's or a leg's tip and is bridged by it
            for (int o = 0; o < 4; ++o)
            {
                const int step = 32 >> o, nP = kN / step;
                const double a = std::pow (0.57, (double) o);
                double pts[kN / 1] {};
                for (int p = 0; p < nP; ++p) pts[p] = rng.sym();
                for (int i = 0; i < kN; ++i)
                {
                    const int p = i / step; const double f = (double) (i - p * step) / step, c = 0.5 - 0.5 * std::cos (kPi * f);
                    tmp[i] += a * (pts[p] + (pts[(p + 1) % nP] - pts[p]) * c);
                }
            }
            if (ridges > 0.0)
            {
                // a ridge every 'ridges' metres: a sharp rise and a slow fall (a scale's or a grain's edge), jittered; a
                // whole number of ridges fits the profile so it wraps without a seam
                const int nr = std::max (1, (int) std::lround (len / std::max (dx * 3.0, ridges)));
                double edges[512] {}; const int ne = std::min (nr, 511);
                for (int r = 0; r < ne; ++r) edges[r] = ((double) r + 0.3 * rng.sym()) / ne;
                for (int i = 0; i < kN; ++i)
                {
                    const double u = (double) i / kN * ne; int r = (int) u; r = clampv (r, 0, ne - 1);
                    double ph = u - r; ph = clampv (ph, 0.0, 0.999);
                    const double saw = ph < 0.12 ? ph / 0.12 : 1.0 - (ph - 0.12) / 0.88;
                    tmp[i] = tmp[i] * (1.0 - ridgeShare) + ridgeShare * 3.0 * saw * (0.7 + 0.3 * std::abs (edges[r] * ne - r + 0.5));
                }
            }
            double m = 0.0; for (double v : tmp) m += v; m /= kN;
            double s = 0.0; for (double v : tmp) s += (v - m) * (v - m); s = std::sqrt (s / kN) + 1e-12;
            for (int i = 0; i < kN; ++i) h[i] = (float) ((tmp[i] - m) / s * rms);
        }
        inline double at (double x) const
        {
            double p = x / dx; p -= std::floor (p / kN) * kN;
            const int i = (int) p; const double f = p - i;
            return h[i % kN] + (h[(i + 1) % kN] - h[i % kN]) * f;
        }
    };

    // ---------------------------------------------------------------------------------------------------- Tip
    struct Tip
    {
        double sr = 48000.0, dt = 1.0 / 48000.0;
        double m = 1e-3, kc = 1e6, lamC = 0.5;          // tip mass (kg), Hertz stiffness (N/m^1.5), Hunt-Crossley damping (s/m)
        double y = 0.0, vy = 0.0, penPrev = 0.0;         // the tip's height and upward speed
        double x = 0.0, ux = 0.0, vx = 0.0;              // position along the path; the tip's bend from its base, and its speed
        double kt = 100.0, ct = 0.01;                    // the tip's springiness along the path (the tool's first bend) and its damping
        double z = 0.0, s0 = 1e4, s1 = 1.0, s2 = 0.0, mus = 0.6, muk = 0.4, vs = 0.02;   // LuGre bristles and the friction law
        double Fn = 0.0, Ft = 0.0;                       // this sample's normal and friction forces (N)
        bool touching = false; int lifts = 0;
        int dec = 1, ph = 0;                             // above 64 kHz the tip is solved every other sample (the same physics as at 48 kHz), its forces held

        // mass, the load it is pressed down with (N, to size the contact), the contact's frequency (Hz), the tool's bend
        // frequency along the path (Hz), friction (static, kinetic, Stribeck speed m/s)
        void init (double rate, double mass, double load, double fContact, double fBend, double muS, double muK, double vStr)
        {
            dec = std::max (1, (int) std::lround (rate / 48000.0)); ph = 0;
            sr = rate / dec; dt = 1.0 / sr; m = std::max (1e-6, mass);
            fContact = std::min (fContact, 0.07 * sr); fBend = std::min (fBend, 0.05 * sr);
            const double kl = m * std::pow (kTau * fContact, 2.0);
            kc = std::pow (kl / (1.5 * std::cbrt (std::max (1e-6, load))), 1.5);
            lamC = 3.0;   // Hunt-Crossley: restitution about 0.5 at the bumps' typical closing speed of a few cm/s to a fraction of a m/s
            kt = m * std::pow (kTau * fBend, 2.0); ct = 2.0 * 0.04 * std::sqrt (kt * m);
            s0 = kt * 3.0; s1 = 2.0 * 0.3 * std::sqrt (s0 * m) * 0.2; s2 = 0.0;
            mus = muS; muk = muK; vs = vStr;
            y = 0.0; vy = 0.0; penPrev = 0.0; x = 0.0; ux = vx = 0.0; z = 0.0; Fn = Ft = 0.0; touching = false; lifts = 0;
        }
        // drive: the base's speed along the path (m/s); load: how hard the limb presses (N); the profile under the tip
        inline void tick (double drive, double load, const Profile& P)
        {
            if (++ph >= dec) { ph = 0; step (drive, load, P); }
        }
        inline void step (double drive, double load, const Profile& P)
        {
            // along the path: LuGre friction on the tip's sliding speed, against its bend
            const double v = drive + vx;
            const double av = std::abs (v);
            const double g = std::max (1e-9, (muk + (mus - muk) * std::exp (-(v / vs) * (v / vs))) * std::max (0.0, Fn) / s0);
            const double zn = (z + dt * v) / (1.0 + dt * av / g);
            const double dz = (zn - z) * sr; z = zn;
            Ft = Fn > 0.0 ? -(s0 * z + s1 * dz + s2 * v) : 0.0;
            if (Fn <= 0.0) z *= 0.9;
            const double ax = (-kt * ux - ct * vx + Ft) / m;
            vx += ax * dt; ux += vx * dt;
            if (! std::isfinite (ux) || std::abs (ux) > 0.05) { ux = 0.0; vx = 0.0; z = 0.0; }
            x += (drive + vx) * dt;
            // upward: Hertz contact with the profile under the tip, the load pressing it down, solved implicitly against
            // where the tip will be at the end of the step (so a steep bump at speed cannot overshoot into the surface)
            const double hN = P.at (x);
            const double yP = y + dt * vy - dt * dt * load / m;
            const double D0 = hN - yP, alpha = dt * dt / m;
            double F = 0.0, pen = 0.0;
            if (D0 > 0.0)
            {
                auto force = [&] (double d) { const double f = kc * d * std::sqrt (d) * (1.0 + lamC * (d - penPrev) * sr); return f > 0.0 ? f : 0.0; };
                double lo = 0.0, hi = D0, d = D0 * 0.5;
                for (int it = 0; it < 10; ++it)
                {
                    const double gd = d - D0 + alpha * force (d);
                    if (gd > 0.0) hi = d; else lo = d;
                    const double sq = std::sqrt (d), fd = kc * (1.5 * sq * (1.0 + lamC * (d - penPrev) * sr) + d * sq * lamC * sr);
                    double dn = d - gd / (1.0 + alpha * std::max (0.0, fd));
                    if (! (dn > lo && dn < hi)) dn = 0.5 * (lo + hi);
                    if (std::abs (dn - d) < 1e-14) { d = dn; break; }
                    d = dn;
                }
                pen = d; F = force (d);
                touching = true;
            }
            else if (touching) { touching = false; ++lifts; }
            penPrev = pen;
            vy += (F - load) / m * dt; vy = clampv (vy, -5.0, 5.0); y += vy * dt;
            if (! std::isfinite (y) || ! std::isfinite (vy)) { y = hN; vy = 0.0; }
            if (y < hN - 0.01) { y = hN; vy = 0.0; }   // never sinks out of its own surface
            if (y > hN + 0.005) { y = hN + 0.005; vy = std::min (vy, 0.0); }   // nor is thrown clear of it (the limb holds it)
            Fn = F;
        }
        // the tip resting on its surface before it starts (no landing transient)
        void settle (double load, const Profile& P)
        {
            const double pen0 = std::pow (std::max (1e-9, load) / kc, 2.0 / 3.0);
            y = P.at (x) - pen0; vy = 0.0; penPrev = pen0; Fn = load; touching = true;
        }
    };

    // ---------------------------------------------------------------------------------------------------- Clicks
    struct Clicks
    {
        struct C { long at = 0; int len = 1; double amp = 0.0, side = 0.0, sn = 0.0, cs = 1.0, cw = 1.0, sw = 0.0; bool live = false; };
        C c[40];
        double prevL = 0.0, prevR = 0.0;
        void clear() { for (auto& x : c) x.live = false; prevL = prevR = 0.0; }
        bool any() const { for (auto& x : c) if (x.live) return true; return prevL != 0.0 || prevR != 0.0; }
        // contact time of two grains (s): Hertz, from radius (m), Young's modulus (Pa), density, closing speed (m/s)
        static double hertzTime (double r, double E, double rho, double v)
        {
            const double m = 4.18879 * r * r * r * rho, ms = 0.5 * m, Rs = 0.5 * r, Es = E / (2.0 * 0.91);
            return 2.87 * std::pow (ms * ms / (Rs * Es * Es * std::max (1e-4, v)), 0.2);
        }
        // one contact: at sample 'at', lasting tc seconds, its peak force F (N), side -1..1
        void spawn (long at, double sr, double tc, double F, double side)
        {
            C* q = nullptr;
            for (auto& x : c) if (! x.live) { q = &x; break; }
            if (! q) { q = &c[0]; for (auto& x : c) if (x.at < q->at) q = &x; }
            q->at = at; q->len = std::max (1, (int) std::lround (std::max (tc, 60e-6) * sr));   // no contact shorter than 60 us: the same at every rate
            q->amp = F; q->side = side; q->live = true;
            const double w = kPi / (double) (q->len + 1); q->cw = std::cos (w); q->sw = std::sin (w); q->sn = 0.0; q->cs = 1.0;   // the half sine, by rotation
        }
        // F: the summed contact force (it can drive a body's modes); L and R: what is heard (its rate of change)
        inline double tick (long t, double& L, double& R)
        {
            double F = 0.0, fl = 0.0, fr = 0.0;
            for (auto& x : c)
            {
                if (! x.live || t < x.at) continue;
                const long k = t - x.at;
                if (k > x.len) { x.live = false; continue; }
                const double s = std::max (0.0, x.sn);   // sin (pi k / (len + 1))
                const double nsn = x.sn * x.cw + x.cs * x.sw; x.cs = x.cs * x.cw - x.sn * x.sw; x.sn = nsn;
                const double f = x.amp * s * std::sqrt (s);
                F += f; fl += f * (0.5 - 0.5 * x.side); fr += f * (0.5 + 0.5 * x.side);
            }
            L = fl - prevL; R = fr - prevR; prevL = fl; prevR = fr;
            return F;
        }
    };

    // ---------------------------------------------------------------------------------------------------- Snaps
    // facets of thin curved sheets (leaves, plates): each belongs to one sheet's modes; load raises the strain of all;
    // when a facet's strain passes its threshold it buckles through, striking its sheet with the energy it held
    template <int Sheets, int Facets>
    struct Snaps
    {
        Modes<4> sheet[Sheets];
        double thr[Facets] {}, strain[Facets] {}, share[Facets] {}; int owner[Facets] {};
        double outW = 1.0; int events = 0;
        void init (double sr, Rng& rng, double f1, double t60, double mass, double spreadF)
        {
            for (int s = 0; s < Sheets; ++s)
            {
                sheet[s].clear();
                const double f = f1 * std::pow (spreadF, rng.sym());
                static const double r[4] = { 1.0, 1.62, 2.31, 3.4 };
                for (int k = 0; k < 4; ++k) sheet[s].add (sr, f * r[k] * rng.range (0.93, 1.07), t60 / (1.0 + 0.4 * k), mass, rng.range (0.5, 1.0) * (k & 1 ? -1.0 : 1.0), kTau * f * r[k]);
            }
            for (int i = 0; i < Facets; ++i) { owner[i] = i % Sheets; redraw (i, rng); strain[i] = rng.next() * thr[i]; share[i] = rng.range (0.3, 1.0); }
            events = 0;
        }
        void redraw (int i, Rng& rng) { thr[i] = std::pow (std::max (1e-6, rng.next()), -0.45) * 0.4; }   // a heavy tail: most facets give early and softly, a few hold on and give big
        // load: strain added this control block, shared by the facets; J: impulse scale (N s)
        void load (double amount, double J, Rng& rng)
        {
            for (int i = 0; i < Facets; ++i)
            {
                strain[i] += amount * share[i] * rng.range (0.6, 1.4);
                if (strain[i] >= thr[i])
                {
                    const double e = strain[i];
                    sheet[owner[i]].impulse (J * std::sqrt (e) * (rng.next() < 0.5 ? 1.0 : -1.0));
                    strain[i] = 0.0; redraw (i, rng); ++events;
                }
            }
        }
        inline double tick() { double o = 0.0; for (auto& s : sheet) o += s.tick (0.0); return o * outW; }
    };

    // ---------------------------------------------------------------------------------------------------- Fibers
    // equal load sharing: thresholds sorted, so the weakest intact fiber is always the next to go
    struct Fibers
    {
        static constexpr int kN = 128;
        double thr[kN] {}; int broken = 0;
        void init (Rng& rng, double shape)   // Weibull shape: high (8) brittle and even, low (2) a wide spread
        {
            for (int i = 0; i < kN; ++i) thr[i] = std::pow (-std::log (std::max (1e-9, 1.0 - rng.next())), 1.0 / shape);
            std::sort (thr, thr + kN); broken = 0;
        }
        // the total load on the bundle (in units of a fiber's mean strength times kN); calls onBreak (energy) for
        // every fiber that goes, in order, the avalanche included. Returns how many broke.
        template <class F> int load (double total, F&& onBreak)
        {
            int n = 0;
            while (broken < kN)
            {
                const double per = total * kN / (double) (kN - broken);
                if (per < thr[broken]) break;
                onBreak (thr[broken] * thr[broken]);   // the strain energy a fiber held at its breaking load
                ++broken; ++n;
            }
            return n;
        }
        double intact() const { return (double) (kN - broken) / kN; }
        bool gone() const { return broken >= kN; }
    };

    // ---------------------------------------------------------------------------------------------------- Swish
    struct Swish
    {
        SVF shed; Biq lowHP; double Fprev = 0.0, sr = 48000.0, nb = 1.0;
        void init (double rate) { sr = rate; nb = std::sqrt (sr / 48000.0); shed.clear(); lowHP.hp (sr, 25.0, 0.7); lowHP.clear(); Fprev = 0.0; }
        // U: speed (m/s), d: the limb's thickness (m), A: its frontal area (m^2); returns the pressure (arbitrary units)
        inline double tick (double U, double d, double A, Noise& nz, int& ctlN)
        {
            const double Fd = 0.5 * 1.2 * 1.1 * A * U * std::abs (U);
            const double push = lowHP.run ((Fd - Fprev) * sr) * 0.002;   // dF/dt: the far field of the force (a dipole)
            Fprev = Fd;
            const double au = std::abs (U);
            if ((ctlN++ & 7) == 0)
            {
                const double Re = au * d / 1.5e-5;
                const double f = 0.2 * au / std::max (1e-3, d);
                shed.set (sr, clampv (f, 40.0, 0.4 * sr), clampv (8.0 - 2.2 * std::log10 (std::max (10.0, Re)), 0.7, 6.0));
            }
            // shedding: dipole intensity grows as U^6 (amplitude U^3), with the limb's span
            const double tone = shed.bp (nz() * nb) * au * au * au * std::sqrt (A) * 0.004;
            return push + tone;
        }
    };

    // ---------------------------------------------------------------------------------------------------- Land
    // a soft mass landing (no gravity in the contact: it lasts milliseconds): Hunt-Crossley, so it presses in, slows,
    // and leaves again at its restitution speed. Its force is what the ground feels.
    struct Land
    {
        struct L { double m = 1, k = 1, lam = 0, x = 0, v = 0; long at = 0; bool live = false; };
        L p[8];
        void clear() { for (auto& q : p) q.live = false; }
        // mass (kg), landing speed (m/s), the contact's length (s), how dead (0 springy, 1 no rebound)
        void add (long at, double mass, double v, double tc, double dead)
        {
            L* q = nullptr;
            for (auto& x : p) if (! x.live) { q = &x; break; }
            if (! q) { q = &p[0]; for (auto& x : p) if (x.at < q->at) q = &x; }
            q->m = std::max (1e-5, mass); q->v = std::max (0.01, v); q->x = 0.0; q->at = at; q->live = true;
            q->k = q->m * std::pow (3.21 / std::max (1e-4, tc), 2.5) / std::sqrt (q->v);
            q->lam = clampv (dead, 0.0, 0.95) * 1.5 / q->v;
        }
        inline double tick (long t, double dt)
        {
            double F = 0.0;
            for (auto& q : p)
            {
                if (! q.live || t < q.at) continue;
                double f = 0.0;
                if (q.x > 0.0) { f = q.k * q.x * std::sqrt (q.x) * (1.0 + q.lam * q.v); if (f < 0.0) f = 0.0; }
                q.v -= f / q.m * dt;
                q.x += q.v * dt;
                F += f;
                if ((q.x < 0.0 && q.v < 0.0) || ! std::isfinite (q.x)) q.live = false;
            }
            return F;
        }
        bool any() const { for (auto& q : p) if (q.live) return true; return false; }
    };

    // ---------------------------------------------------------------------------------------------------- Kicks
    // impulses decided at the control rate but landing on their own sample (so a burst of breaks is not bunched onto
    // the control grid, which would ring at the control rate)
    struct Kicks
    {
        // an impulse J, given over 'len' samples as a raised cosine (a fracture lets its load go over a short time,
        // not in one instant, so it does not strike every mode in phase)
        struct K { long at = 0; double J = 0.0; int to = 0, len = 1; bool live = false; };
        K k[48];
        void clear() { for (auto& x : k) x.live = false; }
        void add (long at, double J, int to = 0, int len = 1)
        {
            for (auto& x : k) if (! x.live) { x.at = at; x.J = J; x.to = to; x.len = std::max (1, len); x.live = true; return; }
        }
        // the impulse due now for target 'to' (summed)
        inline double take (long t, int to)
        {
            double J = 0.0;
            for (auto& x : k)
            {
                if (! x.live || x.to != to || x.at > t) continue;
                if (x.len == 1) { J += x.J; x.live = false; continue; }
                const long i = t - x.at;
                if (i >= x.len) { x.live = false; continue; }
                J += x.J * (1.0 - std::cos (kTau * (i + 0.5) / x.len)) / x.len;
                if (i == x.len - 1) x.live = false;
            }
            return J;
        }
    };
}
