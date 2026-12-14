#pragma once

// Pestilence: the engine (no JUCE).
//  - The swarm: up to 400 agents moving round the listener in 3D (a light flocking model: each agent seeks its own
//    place in the swarm, wanders, rests and runs; the behaviour moves the places), with one-shot actions on top.
//  - Level of detail, like a game engine: the 32 agents that would be heard best get full voices (Creature, with a
//    Doppler delay, air absorption and their own direction); everyone else is the mass (MassGen), one stream per
//    kind and direction whose density, spectrum and level follow the agents it stands for. An agent crossfades
//    between the two, so a voice taking over or letting go is never heard as a jump.
//  - Output: sk::Spatial (stereo, binaural with near-field objects for the voices, 5.1, 7.1, the kit's LFE send),
//    a small FDN room, a DC blocker, Volume and a look-ahead peak limiter (2 ms, latency = the look-ahead).
// Renders 32-sample blocks into the 8 kit slots (L R C LFE Ls Rs Lsr Rsr).

#include "SkSpatial.h"
#include "PestilenceKinds.h"

namespace pst
{
    constexpr int kBlk = 32, kVoices = 32, kMaxAgents = 400, kSectors = 8, kSimEvery = 2;
    enum Behaviour { bMill = 0, bCircle, bApproach, bPass, bScatter, bGather, kNumBehaviours };
    enum ActionType { aScatter = 0, aPass, aGather, aBurst, kNumActions };
    inline const char* const* behaviourNames() { static const char* const n[] = { "Mill", "Circle", "Approach", "Pass", "Scatter", "Gather" }; return n; }
    inline const char* const* actionNames() { static const char* const n[] = { "Scatter", "Pass", "Gather", "Burst" }; return n; }

    // what the parameters ask for, in engine units
    struct Settings
    {
        int kindA = kRats, kindB = kFlies; double blend = 0.0; int count = 60; double agit = 0.35; int behav = bMill;
        double dist = 3.0, spread = 2.5, height = 0.0, size = 0.5, speed = 0.5; int surface = sfStone;
        double room = 0.25; int seed = 1; double vol = 0.8;
    };

    struct Agent
    {
        double x = 0, y = 3, z = 0, vx = 0, vy = 0, vz = 0;   // metres (x right, y ahead, z up from the ears), m/s
        double ox = 0, oy = 0, oz = 0;                        // its place in the swarm (inside a unit ball)
        double fx = 0, fy = 0, fz = 0;                        // the way it runs in an action
        double alive = 0, aliveT = 0, act = 1, actTimer = 0, sizeJ = 1, delay = 0, since = 0;
        double d = 3, az = 0, el = 0, g = 0, mv = 0, score = 0;
        int kind = 0, state = 0, spawnMode = 0, voice = -1; bool respawn = false, slowOut = false, chosen = false;
        double vgain = 0; unsigned gen = 0;
    };

    struct Voice
    {
        Creature cr; int agent = -1; unsigned gen = 0; bool live = false;
        float buf[kBlk] {};
        Delay dl; double dly = 0, dlyT = 0; OnePole air; double g = 0, gT = 0, env = 0, envT = 0, send = 0, sendT = 0;
        sk::Pan pan, panT; sk::BinObj bin;
    };

    struct View
    {
        int n = 0;
        float x[kMaxAgents] {}, y[kMaxAgents] {}, lv[kMaxAgents] {};
        unsigned char kind[kMaxAgents] {}, voiced[kMaxAgents] {};
        float cloudAz[kSectors] {}, cloudDist[kSectors] {}, cloudLvl[kSectors] {};
        float peak[kMaxCh] {}; int fmt = 0; float gate = 0, agit = 0, gr = 1; int voices = 0, alive = 0;
        int action = -1; float actionProg = 0; unsigned actions = 0; int behaviour = 0; float ax = 0, ay = 3;
        bool hold = false, running = false; int notesHeld = 0;   // filled by the Dsp
    };

    inline double gDist (double d) { return 1.0 / std::max (0.3, d); }

    struct Engine
    {
        double sr = 48000.0; int fmt = 0; sk::OutMode mode = sk::OutMode::stereo; double lfe = 0.3;
        Settings s, applied; bool first = true;
        Agent ag[kMaxAgents]; Voice voice[kVoices];
        MassGen mass[kNumKinds][kSectors]; MassIn mIn[kNumKinds][kSectors];
        sk::Pan mPan[kNumKinds][kSectors], mPanT[kNumKinds][kSectors]; OnePole mAir[kNumKinds][kSectors];
        double mSend[kNumKinds][kSectors] {}, mLvl[kNumKinds][kSectors] {}, mDist[kNumKinds][kSectors] {}, mAz[kNumKinds][kSectors] {};
        bool mOn[kNumKinds][kSectors] {};
        float mbuf[kBlk] {};
        sk::Spatial sp; sk::Fdn8 fdn;
        double busV[sk::MaxV][kBlk] {}, earL[kBlk] {}, earR[kBlk] {}, sendB[kBlk] {}, gateB[kBlk] {};
        double outBlk[kBlk][kMaxCh] {};
        Noise rs;                                 // the simulation's random numbers
        // the swarm as a whole
        double ax = 0, ay = 3, az0 = 0, tB = 0, theta = 0, passPh = 0, simT = 0;
        double agS = 0.35, agE = 0.35, boost = 0, ccAg = 0, volS = 0.8, roomS = 0.25, speedF = 1, sizeF = 1;
        int countS = 60, blockN = 0, tickN = 0;
        // actions
        int aType = -1; double aT = 0, aDur = 0, aStr = 1; double p0x = 0, p0y = 0, p1x = 0, p1y = 0, hx = 0, hy = 0, hz = 0;
        unsigned actions = 0; bool oneShot = false;
        // the gate: Run, held notes, the Hold button, a running action
        bool gateOpen = true; double gate = 0.0, gateK = 0.0, dip = 1.0, idle = 0.0; bool reseedDue = false;
        // master
        OnePole dcb[kMaxCh]; double limEnv = 0, limRel = 0, gr = 1, grHold = 1, mpk[kMaxCh] {};
        // look-ahead limiter: the sound is delayed by `look` samples; the gain each sample needs is the lowest over the
        // next `look` samples, smoothed by a box of the same length, so it is down before the peak arrives (no gain steps)
        static constexpr int kMaxLook = 512;
        int look = 96, lpos = 0; double limSum = 0.0, limRelK = 0.0;
        double ldel[kMaxCh][kMaxLook] {}, lgain[kMaxLook] {}, lbox[kMaxLook] {};
        int lookSamples() const { return look; }
        unsigned events = 0;

        // ------------------------------------------------------------------------------------------ setup
        void prepare (double rate)
        {
            sr = rate > 0.0 ? rate : 48000.0;
            sp.prepare (sr); sp.setMode (mode, true); sp.setLfe (lfe);
            fdn.prepare (sr, 1.2, 777u); fdn.set (0.75, 0.9, 5200.0, 0.6); fdn.setDiffusion (0.6);
            const int maxDl = (int) (45.0 / 343.0 * sr) + 64;
            for (auto& v : voice) { v.dl.init (maxDl); v.bin.prepare (sr); }
            for (auto& d : dcb) d.setHz (sr, 12.0);
            limRel = std::exp (-1.0 / (0.12 * sr));
            look = std::max (8, std::min (kMaxLook - 1, (int) std::lround (0.002 * sr)));
            limRelK = 1.0 - std::exp (-1.0 / (0.030 * sr));
            gateK = 0.0;
            reset();
        }

        void setOutput (sk::OutMode m, double lfeAmt)
        {
            lfe = clampv (lfeAmt, 0.0, 1.0); sp.setLfe (lfe);
            if (m != mode || first) { mode = m; sp.setMode (m, true); fmt = m == sk::OutMode::surround71 ? 2 : m == sk::OutMode::surround51 ? 1 : 0; for (auto& v : voice) v.bin.reset(); }
        }
        int outChannels() const { return fmt == 2 ? 8 : fmt == 1 ? 6 : 2; }

        void reset()
        {
            fdn.reset();
            for (auto& d : dcb) d.y = 0.0;
            limEnv = 0; gr = grHold = 1; for (auto& p : mpk) p = 0;
            lpos = 0; limSum = 0.0;
            for (auto& d : ldel) for (auto& x : d) x = 0.0;
            for (auto& x : lgain) x = 1.0;
            for (auto& x : lbox) x = 1.0;
            limSum = (double) look;
            aType = -1; boost = 0; ccAg = 0; gate = 0.0; dip = 1.0; idle = 0.0; blockN = tickN = 0; simT = 0;
            agS = agE = s.agit; volS = s.vol; roomS = s.room;
            reseed();
        }

        // a new swarm from the seed (positions, traits), all voices and streams quiet
        void reseed()
        {
            applied = s;
            rs.seed (0x51u + (std::uint32_t) s.seed * 2654435761u);
            for (auto& v : voice)
            {
                v.live = false; v.agent = -1; v.gen = 0; v.dl.clear(); v.bin.reset(); v.air.y = 0.0;
                v.dly = v.dlyT = v.g = v.gT = v.env = v.envT = v.send = v.sendT = 0.0; v.pan = sk::Pan(); v.panT = sk::Pan();
                std::fill (v.buf, v.buf + kBlk, 0.0f);
            }
            for (int k = 0; k < kNumKinds; ++k)
                for (int q = 0; q < kSectors; ++q)
                {
                    mass[k][q].start (k, (std::uint32_t) (s.seed * 131 + k * 17 + q * 5 + 1), sr);
                    mIn[k][q] = MassIn(); mOn[k][q] = false; mLvl[k][q] = 0; mSend[k][q] = 0; mAir[k][q].y = 0; mDist[k][q] = 0; mAz[k][q] = 0;
                    mPan[k][q] = sk::Pan(); mPanT[k][q] = sk::Pan();
                }
            tB = 0; theta = rs.uni() * kTau; passPh = 0.3;   // a pass starts 12 m to the left, already on its way
            speedF = std::pow (2.0, (s.speed - 0.5) * 2.85); sizeF = std::pow (2.0, (0.5 - s.size) * 2.0);
            anchor();
            countS = s.count;
            for (int i = 0; i < kMaxAgents; ++i)
            {
                Agent& a = ag[i]; a = Agent();
                double ox, oy, oz;
                do { ox = rs.range (-1, 1); oy = rs.range (-1, 1); oz = rs.range (-1, 1); } while (ox * ox + oy * oy + oz * oz > 1.0);
                a.ox = ox; a.oy = oy; a.oz = oz; a.sizeJ = rs.range (0.86, 1.14);
                a.act = 1; a.actTimer = rs.range (0.2, 3.0);
                a.kind = wantKind (i);
                if (i < countS) { place (a, 0); a.state = 1; a.alive = 0.0; a.aliveT = 1.0; }
            }
            first = false;
        }

        int wantKind (int i) const { return hash01 ((std::uint32_t) i, (std::uint32_t) s.seed * 7u + 3u) < s.blend ? s.kindB : s.kindA; }
        const KindInfo& kinfo (const Agent& a) const { return kindInfo (a.kind); }

        // where the swarm's middle is for the behaviour now
        void anchor()
        {
            const double H = s.height, D = s.dist;
            ax = 0.0; ay = D; az0 = H;
            if (s.behav == bApproach)
            {
                const double p = sstep (tB / (10.0 / speedF));
                ay = lerp (D, 0.45, p);
            }
            else if (s.behav == bPass)
            {
                const double X = 30.0, f = passPh - std::floor (passPh);
                ax = -X + 2.0 * X * f; ay = D;
            }
        }

        // put an agent somewhere: 0 its place in the swarm, 1 the hole, 2 the pass's start, 3 the far ring, 4 the middle
        void place (Agent& a, int how)
        {
            const KindInfo& K = kinfo (a);
            const double S = s.spread, vz = K.vSpread;
            double x = ax + S * a.ox, y = ay + S * a.oy, z = az0 + S * a.oz * vz;
            if (how == 1) { x = hx + rs.range (-0.15, 0.15); y = hy + rs.range (-0.15, 0.15); z = hz; }
            else if (how == 2) { x = p0x + S * 0.5 * a.ox; y = p0y + S * 0.5 * a.oy; }
            else if (how == 3) { const double t = rs.uni() * kTau; x = ax + std::sin (t) * S * 3.0; y = ay + std::cos (t) * S * 3.0; }
            else if (how == 4) { x = ax + S * 0.3 * a.ox; y = ay + S * 0.3 * a.oy; z = az0 + S * 0.3 * a.oz * vz; }
            if (K.crawler) z = az0;
            a.x = x; a.y = y; a.z = std::max (-1.45, z);
            const double v = K.vCalm * speedF * 0.5;
            a.vx = rs.range (-v, v); a.vy = rs.range (-v, v); a.vz = K.crawler ? 0.0 : rs.range (-v, v) * 0.3;
            if (how == 1)
            {
                // out of the hole: away from it, fanning out
                double dx = x - 0.0, dy = y - 0.0; const double r = std::sqrt (dx * dx + dy * dy) + 1e-9; dx /= r; dy /= r;
                const double t = rs.range (-1.3, 1.3), c = std::cos (t), sn = std::sin (t);
                a.fx = -(dx * c - dy * sn); a.fy = -(dx * sn + dy * c); a.fz = K.crawler ? 0.0 : rs.range (-0.2, 0.6);
                const double vb = std::max (1.2, std::max (K.vFrenzy, 1.5) * speedF) * 1.6;
                a.vx = a.fx * vb; a.vy = a.fy * vb; a.vz = a.fz * vb * 0.5;
            }
            a.since = 0.0; a.spawnMode = how; ++a.gen;
            derive (a);
        }

        inline void derive (Agent& a) const
        {
            const double h = std::sqrt (a.x * a.x + a.y * a.y);
            a.d = std::sqrt (h * h + a.z * a.z) + 1.0e-9;
            a.az = std::atan2 (a.x, a.y); a.el = std::atan2 (a.z, h);
            a.g = gDist (a.d) * kinfo (a).loud * std::pow (sizeF, -0.6);
        }

        // ------------------------------------------------------------------------------------------ actions
        void fire (int type, double strength, std::uint32_t varSeed = 0)
        {
            if (type < 0 || type >= kNumActions) return;
            Noise r; r.seed (varSeed ? varSeed : rs.next() | 1u);
            aType = type; aT = 0.0; aStr = clampv (strength, 0.1, 1.5); ++actions;
            boost = std::min (1.0, boost + (type == aGather ? 0.4 : 0.6) * aStr);
            const double S = s.spread, D = s.dist;
            switch (type)
            {
                case aScatter:
                    aDur = 2.5;
                    for (auto& a : ag)
                    {
                        double dx = a.x - ax, dy = a.y - ay, dz = kinfo (a).crawler ? 0.0 : a.z - az0;
                        double r0 = std::sqrt (dx * dx + dy * dy + dz * dz);
                        if (r0 < 0.05) { dx = r.range (-1, 1); dy = r.range (-1, 1); dz = 0.0; r0 = std::sqrt (dx * dx + dy * dy) + 1e-9; }
                        a.fx = dx / r0; a.fy = dy / r0; a.fz = dz / r0 + (kinfo (a).crawler ? 0.0 : 0.25); a.act = 1.0;
                    }
                    break;
                case aPass:
                {
                    const double beta = r.range (-kPi, kPi), dd = std::max (0.8, 0.4 * D), X = 25.0;
                    const double c = std::cos (beta), sn = std::sin (beta);
                    p0x = -X * c - dd * sn; p0y = -X * sn + dd * c; p1x = X * c - dd * sn; p1y = X * sn + dd * c;
                    aDur = clampv (2.0 * X / 6.0 + 0.8, 4.0, 10.0) / std::sqrt (clampv (speedF, 0.5, 2.0));
                    int k = 0;
                    for (auto& a : ag)
                    {
                        a.respawn = a.state == 1; a.slowOut = true; a.spawnMode = 2;
                        a.delay = r.range (0.0, 0.7) + (a.state == 1 ? 0.0 : 0.0); a.act = 1.0; ++k;
                    }
                    break;
                }
                case aGather:
                    aDur = 3.0;
                    for (auto& a : ag) a.act = 1.0;
                    break;
                case aBurst:
                {
                    const double beta = r.range (-2.1, 2.1), rr = std::max (1.2, 0.6 * D);
                    hx = rr * std::sin (beta); hy = rr * std::cos (beta); hz = s.height;
                    aDur = 3.5;
                    for (auto& a : ag)
                    {
                        a.respawn = a.state == 1; a.slowOut = true; a.spawnMode = 1;
                        a.delay = 0.05 + std::pow (r.uni(), 1.6) * 1.4; a.act = 1.0;
                    }
                    break;
                }
                default: break;
            }
            (void) S;
        }

        // ------------------------------------------------------------------------------------------ the simulation
        void simTick()
        {
            const double dt = kSimEvery * kBlk / sr;
            simT += dt; tB += dt;
            // smoothed settings
            const double k5 = coefFor (0.08, 1.0 / dt);
            agS += (s.agit - agS) * k5;
            boost *= std::exp (-dt / 1.6);
            agE = clampv (agS + boost + ccAg, 0.0, 1.0);
            speedF = std::pow (2.0, (s.speed - 0.5) * 2.85); sizeF = std::pow (2.0, (0.5 - s.size) * 2.0);
            countS = s.count;
            if (s.behav != applied.behav) { tB = 0.0; applied.behav = s.behav; if (s.behav == bPass) passPh = 0.3; }
            { const KindInfo& KA = kindInfo (s.kindA); theta += dt * lerp (KA.vCalm, KA.vFrenzy, agE) * speedF * 0.7 / std::max (0.6, s.dist) + dt * 0.05; }
            if (s.behav == bPass) passPh += 0.8 * std::max (1.0, 2.5 * speedF * (0.6 + agE)) / 60.0 * dt;
            anchor();
            if (aType >= 0) { aT += dt; if (aT >= aDur) aType = -1; }

            const double S = s.spread, D = s.dist;
            const double kIn = coefFor (0.15, 1.0 / dt), kOut = coefFor (0.025, 1.0 / dt), kSlow = coefFor (0.35, 1.0 / dt);
            const double wanderRate = 0.25 + 0.9 * agE;
            int present = 0;
            for (int i = 0; i < kMaxAgents; ++i)
            {
                Agent& a = ag[i];
                const bool want = i < countS;
                const int wk = wantKind (i);
                // presence: fade out to change kind, to leave, or to be put somewhere else; fade in when placed
                if (a.state == 1)
                {
                    if (! want || a.kind != wk || a.respawn) a.aliveT = 0.0;
                    a.alive += (a.aliveT - a.alive) * (a.aliveT > a.alive ? kIn : (a.slowOut ? kSlow : kOut));
                    if (a.aliveT == 0.0 && a.alive < 0.002) { a.state = 0; a.alive = 0.0; a.slowOut = false; if (! a.respawn) a.delay = 0.0; a.respawn = false; }
                }
                if (a.state == 0)
                {
                    if (! want) continue;
                    if (a.delay > 0.0) { a.delay -= dt; continue; }
                    a.kind = wk;
                    const int how = (aType == aPass || aType == aBurst) ? a.spawnMode : (a.spawnMode == 1 || a.spawnMode == 2 ? 0 : a.spawnMode);
                    place (a, how);
                    a.state = 1; a.alive = 0.0; a.aliveT = 1.0;
                }
                ++present;
                move (a, dt, S, D, wanderRate);
                derive (a);
                a.since += dt;
            }
            (void) present;
            if (++tickN % 2 == 0) assignVoices();
            gatherMass();
        }

        void move (Agent& a, double dt, double S, double D, double wanderRate)
        {
            const KindInfo& K = kinfo (a);
            // rest and run: the share of time spent still falls as agitation rises
            const double restShare = a.kind == kSpiders ? lerp (0.7, 0.25, agE) : K.rest * (1.0 - agE) * (1.0 - agE);
            const double mean = a.kind == kSpiders ? lerp (0.9, 0.35, agE) : 1.6;
            a.actTimer -= dt;
            if (a.actTimer <= 0.0)
            {
                const bool rest = rs.uni() < restShare && aType < 0;
                a.act = rest ? 0.0 : 1.0;
                a.actTimer = rs.range (0.4, 1.6) * mean * (rest ? 1.0 + 2.0 * restShare : lerp (1.0, 0.55, agE));
                // a dash: a new place in the swarm to run to (more often, and further, the more agitated), so they scurry,
                // stop and scurry again instead of drifting
                if (! rest && rs.uni() < 0.35 + 0.65 * agE)
                {
                    double nx, ny, nz;
                    do { nx = rs.range (-1, 1); ny = rs.range (-1, 1); nz = rs.range (-1, 1); } while (nx * nx + ny * ny + nz * nz > 1.0);
                    const double m = 0.35 + 0.65 * agE;
                    a.ox += (nx - a.ox) * m; a.oy += (ny - a.oy) * m; a.oz += (nz - a.oz) * m;
                }
            }
            if (aType >= 0) a.act = 1.0;

            // its place in the swarm wanders
            a.ox += rs.range (-1, 1) * wanderRate * dt; a.oy += rs.range (-1, 1) * wanderRate * dt; a.oz += rs.range (-1, 1) * wanderRate * dt;
            const double on = a.ox * a.ox + a.oy * a.oy + a.oz * a.oz;
            if (on > 1.0) { const double m = 1.0 / std::sqrt (on); a.ox *= m; a.oy *= m; a.oz *= m; }

            double vmax = lerp (K.vCalm, K.vFrenzy, std::pow (agE, 1.2)) * speedF;
            const double vz = K.vSpread;
            double gx = ax + S * a.ox, gy = ay + S * a.oy, gz = az0 + S * a.oz * vz;
            switch (s.behav)
            {
                case bCircle:
                {
                    const double R = std::max (0.6, D);
                    const double th = theta + a.ox * S / R * 0.8;
                    gx = R * std::sin (th) + S * 0.35 * a.oy; gy = R * std::cos (th) + S * 0.35 * a.oz; gz = az0 + S * 0.35 * a.oz * vz;
                    break;
                }
                case bScatter:
                {
                    double dx = a.x - ax, dy = a.y - ay; const double r = std::sqrt (dx * dx + dy * dy) + 1e-6;
                    if (r < 0.05) { dx = a.ox; dy = a.oy; }
                    gx = a.x + dx / r * 10.0; gy = a.y + dy / r * 10.0; vmax *= 1.3;
                    if (r > 22.0 && ! oneShot) { a.respawn = true; a.spawnMode = 4; }
                    break;
                }
                case bGather:
                {
                    gx = ax + S * 0.15 * a.ox; gy = ay + S * 0.15 * a.oy; gz = az0 + S * 0.15 * a.oz * vz;
                    const double dx = a.x - ax, dy = a.y - ay;
                    if (! oneShot && dx * dx + dy * dy < (0.3 * S + 0.2) * (0.3 * S + 0.2) && rs.uni() < dt * (0.15 + 0.6 * agE)) { a.respawn = true; a.spawnMode = 3; }
                    break;
                }
                case bPass:
                {
                    const double ex = a.x - gx, ey = a.y - gy;
                    if (! oneShot && ex * ex + ey * ey > (15.0 + 2.0 * S) * (15.0 + 2.0 * S) && a.d > 20.0) { a.respawn = true; a.spawnMode = 0; }
                    vmax = std::max (vmax, 2.5 * speedF * (0.6 + agE));
                    break;
                }
                default: break;
            }

            // an action overrides the behaviour while it runs
            if (aType >= 0)
            {
                const double t = aT;
                switch (aType)
                {
                    case aScatter:
                        gx = a.x + a.fx * 20.0; gy = a.y + a.fy * 20.0; gz = a.z + a.fz * 6.0;
                        vmax = std::max (vmax, K.vFrenzy * speedF) * (1.6 + 0.8 * aStr) + 0.6;
                        break;
                    case aPass:
                    {
                        const double tt = clampv ((t - 0.0) / std::max (0.5, aDur - 0.6), 0.0, 1.0);
                        gx = lerp (p0x, p1x, tt) + S * 0.5 * a.ox; gy = lerp (p0y, p1y, tt) + S * 0.5 * a.oy;
                        vmax = 60.0 / std::max (0.5, aDur - 0.6) * 1.4;
                        break;
                    }
                    case aGather:
                        gx = ax + S * 0.12 * a.ox; gy = ay + S * 0.12 * a.oy; gz = az0 + S * 0.12 * a.oz * vz;
                        vmax = std::max (vmax, K.vFrenzy * speedF) * 1.4 + 0.3;
                        break;
                    case aBurst:
                        if (a.spawnMode == 1 && a.since < 1.6)
                        {
                            const double vb = std::max (1.2, std::max (K.vFrenzy, 1.5) * speedF) * 1.6;
                            gx = a.x + a.fx * vb; gy = a.y + a.fy * vb; gz = a.z + a.fz * vb * 0.3;
                            vmax = vb;
                        }
                        break;
                    default: break;
                }
            }
            if (! oneShot && a.d > 40.0) { a.respawn = true; a.spawnMode = 0; }

            // seek the goal at no more than the top speed, darting a little; resting agents stop
            double dvx = (gx - a.x) * 1.4, dvy = (gy - a.y) * 1.4, dvz = (gz - a.z) * 1.4;
            const double spd = std::sqrt (dvx * dvx + dvy * dvy + dvz * dvz);
            if (spd > vmax) { const double m = vmax / spd; dvx *= m; dvy *= m; dvz *= m; }
            if (! K.crawler || a.kind == kRats)
            {
                const double j = vmax * (0.25 + 0.6 * agE);
                dvx += rs.range (-j, j); dvy += rs.range (-j, j); dvz += K.crawler ? 0.0 : rs.range (-j, j) * 0.5;
            }
            const double still = (a.kind == kFlies || a.kind == kLocusts || a.kind == kBeetles) ? a.act : (0.08 + 0.92 * a.act);
            dvx *= still; dvy *= still; dvz *= still;
            const double resp = K.crawler ? 8.0 : (a.kind == kBats ? 2.5 : 3.5);
            const double kr = std::min (1.0, resp * dt);
            a.vx += (dvx - a.vx) * kr; a.vy += (dvy - a.vy) * kr; a.vz += (dvz - a.vz) * kr;
            a.x += a.vx * dt; a.y += a.vy * dt; a.z += a.vz * dt;
            if (K.crawler) { a.z = az0; a.vz = 0.0; }
            else if (a.z < -1.45) { a.z = -1.45; a.vz = std::abs (a.vz) * 0.3; }
            const double v = std::sqrt (a.vx * a.vx + a.vy * a.vy + a.vz * a.vz);
            a.mv = clampv (v / std::max (0.01, K.vFrenzy * speedF), 0.0, 1.0);
        }

        // the agents heard best get the full voices; a voice keeps its agent until it falls well behind
        void assignVoices()
        {
            float sc[kMaxAgents]; int idx[kMaxAgents]; int n = 0;
            for (int i = 0; i < kMaxAgents; ++i)
            {
                Agent& a = ag[i]; a.chosen = false;
                if (a.state != 1 || a.aliveT == 0.0) { a.score = 0.0; continue; }
                a.score = a.alive * a.g * (0.35 + 0.65 * a.act) * (a.voice >= 0 ? 1.4 : 1.0);
                sc[n] = (float) a.score; idx[n] = i; ++n;
            }
            double keep = 0.0;
            if (n <= kVoices) { for (int j = 0; j < n; ++j) ag[idx[j]].chosen = true; }
            else
            {
                // the kVoices best (partial selection, no allocation)
                int order[kMaxAgents]; for (int j = 0; j < n; ++j) order[j] = j;
                std::nth_element (order, order + kVoices, order + n, [&sc] (int p, int q) { return sc[p] > sc[q]; });
                for (int j = 0; j < kVoices; ++j) ag[idx[order[j]]].chosen = true;
                keep = sc[order[kVoices]] * 0.8;
            }
            for (int v = 0; v < kVoices; ++v)
            {
                Voice& V = voice[v];
                if (! V.live || V.envT == 0.0) continue;
                const Agent& a = ag[V.agent];
                if (a.gen != V.gen || a.state != 1 || a.aliveT == 0.0 || (! a.chosen && a.score < keep)) V.envT = 0.0;
            }
            int freeV = 0;
            for (int i = 0; i < kMaxAgents; ++i)
            {
                Agent& a = ag[i];
                if (! a.chosen || a.voice >= 0) continue;
                while (freeV < kVoices && voice[freeV].live) ++freeV;
                if (freeV >= kVoices) break;
                startVoice (voice[freeV], i);
            }
        }

        void startVoice (Voice& V, int i)
        {
            Agent& a = ag[i];
            V.live = true; V.agent = i; V.gen = a.gen; a.voice = (int) (&V - voice);
            V.cr.start (a.kind, (std::uint32_t) (s.seed * 7919u + (unsigned) i * 104729u + a.gen * 31u + 1u), sr, a.sizeJ);
            V.env = 0.0; V.envT = 1.0; V.dl.clear();
            spatialTargets (V, a, true);
        }

        void spatialTargets (Voice& V, const Agent& a, bool jump)
        {
            V.gT = a.alive * a.g;
            V.dlyT = std::min (V.dl.maxDelay(), a.d / 343.0 * sr);
            V.air.setHz (sr, clampv (20000.0 * std::exp (-a.d / 18.0), 1500.0, 20000.0));
            V.sendT = roomS * (0.25 + 0.75 * std::min (1.0, a.d / 8.0));
            sp.placePan (V.panT, a.az, a.el, clampv (std::sin (a.az) * 1.1, -1.0, 1.0));
            if (sp.binaural()) V.bin.set (a.az, a.el, a.d);
            if (jump) { V.g = V.gT; V.dly = V.dlyT; V.pan = V.panT; V.send = V.sendT; }
        }

        // the mass: every agent without a full voice (or crossfading out of one), by kind and direction
        struct Acc { double w = 0, act = 0, mv = 0, wg2 = 0, p = 0, x = 0, y = 0, z = 0, d = 0, e = 0; };
        Acc acc[kNumKinds][kSectors];
        void gatherMass()
        {
            for (auto& r : acc) for (auto& q : r) q = Acc();
            for (auto& a : ag)
            {
                if (a.state != 1) continue;
                const double w = a.alive * (1.0 - a.vgain);
                if (w < 1.0e-4) continue;
                int q = (int) std::floor ((a.az + kPi) / kTau * kSectors + 0.5); q = ((q % kSectors) + kSectors) % kSectors;
                Acc& c = acc[a.kind][q];
                const double g = a.g, wg = w * g, e = wg * g;
                c.w += w; c.act += w * a.act; c.mv += w * a.mv; c.wg2 += w * g * g; c.p += wg * wg;
                c.x += e * a.x / a.d; c.y += e * a.y / a.d; c.z += e * a.z / a.d; c.d += e * a.d; c.e += e;
            }
            for (int k = 0; k < kNumKinds; ++k)
                for (int q = 0; q < kSectors; ++q)
                {
                    const Acc& c = acc[k][q]; MassIn& m = mIn[k][q];
                    if (c.w < 1.0e-4) { m = MassIn(); continue; }
                    m.count = c.w; m.act = c.act / c.w; m.mv = c.mv / c.w; m.gRms = std::sqrt (c.wg2 / c.w); m.gSum = std::sqrt (c.p);
                    if (! mOn[k][q]) { mOn[k][q] = true; mPan[k][q] = sk::Pan(); }
                    const double h = std::sqrt (c.x * c.x + c.y * c.y);
                    const double azm = h + std::abs (c.z) > 1.0e-12 ? std::atan2 (c.x, c.y) : (q * kTau / kSectors - kPi);
                    const double elm = std::atan2 (c.z, std::max (1.0e-12, h));
                    const double dm = c.e > 1.0e-12 ? c.d / c.e : 3.0;
                    // a stream spread over its sector: the agents' own directions pull it, the sector's middle widens it
                    sp.placePan (mPanT[k][q], azm, elm, clampv (std::sin (azm) * 1.1, -1.0, 1.0));
                    mAir[k][q].setHz (sr, clampv (20000.0 * std::exp (-dm / 18.0), 1500.0, 20000.0));
                    mSend[k][q] = roomS * (0.25 + 0.75 * std::min (1.0, dm / 8.0));
                    mDist[k][q] = dm; mAz[k][q] = azm;
                }
        }

        // ------------------------------------------------------------------------------------------ audio
        void block (int n)
        {
            const int nc = outChannels();
            if (reseedDue && dip < 0.002) { reseed(); reseedDue = false; }
            // the gate and the dip that hides a new seed, per sample
            const double gk = coefFor (gateOpen ? 0.25 : 0.6, sr), dk = coefFor (0.01, sr);
            const double gTarget = gateOpen ? 1.0 : 0.0, dTarget = reseedDue ? 0.0 : 1.0;
            for (int i = 0; i < n; ++i) { gate += (gTarget - gate) * gk; dip += (dTarget - dip) * dk; gateB[i] = gate * dip; }
            idle = (gate < 1.0e-4 && ! gateOpen) ? idle + n / sr : 0.0;
            const bool sleeping = idle > 4.0;

            for (int c = 0; c < sk::MaxV; ++c) std::fill (busV[c], busV[c] + kBlk, 0.0);
            std::fill (earL, earL + kBlk, 0.0); std::fill (earR, earR + kBlk, 0.0); std::fill (sendB, sendB + kBlk, 0.0);

            if (! sleeping)
            {
                if ((blockN++ % kSimEvery) == 0) simTick();
                const double vk = coefFor (0.025, sr), smk = coefFor (0.004, sr), dlk = coefFor (0.03, sr), pk = coefFor (0.01, sr);
                const int nv = sp.channels(); const bool bin = sp.binaural();
                const double vsm = coefFor (0.05, sr / n);
                volS += (s.vol - volS) * vsm; roomS += (s.room - roomS) * vsm;
                Ctl base; base.ag = agE; base.sz = sizeF; base.surface = s.surface;
                // the full voices
                for (auto& V : voice)
                {
                    if (! V.live) continue;
                    Agent& a = ag[V.agent];
                    spatialTargets (V, a, false);
                    Ctl c = base; c.mv = a.mv; c.act = a.act;
                    V.cr.control (c);
                    V.cr.render (V.buf, n);
                    for (int i = 0; i < n; ++i)
                    {
                        V.env += (V.envT - V.env) * vk; V.g += (V.gT - V.g) * smk; V.dly += (V.dlyT - V.dly) * dlk; V.send += (V.sendT - V.send) * pk;
                        V.dl.write (V.buf[i]);
                        double x = V.air.lp (V.dl.read (V.dly)) * V.g * V.env * gateB[i];
                        if (! std::isfinite (x)) x = 0.0;
                        sendB[i] += x * V.send;
                        if (bin) V.bin.process (x, 1.0, earL[i], earR[i]);
                        else { sk::approach (V.pan, V.panT, pk, nv); for (int c2 = 0; c2 < nv; ++c2) busV[c2][i] += x * V.pan.g[c2]; }
                    }
                    a.vgain = V.env;
                    if (V.envT == 0.0 && V.env < 1.0e-4) { V.live = false; a.voice = -1; a.vgain = 0.0; V.agent = -1; }
                }
                // the mass
                for (int k = 0; k < kNumKinds; ++k)
                    for (int q = 0; q < kSectors; ++q)
                    {
                        if (! mOn[k][q]) continue;
                        MassGen& M = mass[k][q];
                        M.control (base, mIn[k][q]);
                        M.render (mbuf, n);
                        if (mIn[k][q].count < 1.0e-4 && M.level < 1.0e-5) { mOn[k][q] = false; continue; }
                        sk::Pan& P = mPan[k][q]; const sk::Pan& PT = mPanT[k][q]; OnePole& air = mAir[k][q]; const double snd = mSend[k][q];
                        for (int i = 0; i < n; ++i)
                        {
                            double x = air.lp (mbuf[i]) * gateB[i];
                            if (! std::isfinite (x)) x = 0.0;
                            sendB[i] += x * snd;
                            sk::approach (P, PT, pk, nv);
                            for (int c2 = 0; c2 < nv; ++c2) busV[c2][i] += x * P.g[c2];
                        }
                        mLvl[k][q] = M.level;
                    }
            }

            // the room, the speakers, the master
            const double roomGain = 0.9;
            const double thr = 0.7;
            for (int i = 0; i < n; ++i)
            {
                sk::Bus b; sp.begin (b);
                for (int c = 0; c < b.n; ++c) b.v[c] = busV[c][i];
                b.earL = earL[i]; b.earR = earR[i];
                double o[8], rl = 0.0, rr = 0.0;
                fdn.processMulti (sendB[i] * roomGain, o, rl, rr);
                sp.reverb (b, o, rl, rr);
                double fr[kMaxCh];
                sp.render (b, fr);
                double peak = 0.0;
                for (int c = 0; c < nc; ++c) { double x = dcb[c].hp (fr[c]) * volS * 0.9; if (! std::isfinite (x)) x = 0.0; fr[c] = x; peak = std::max (peak, std::abs (x)); }
                // write this sample in, read the one `look` samples old; the gain it needs is the lowest of the window
                const int L = look;
                lgain[lpos] = peak > thr ? thr / peak : 1.0;
                double need = 1.0;
                for (int k = 0; k < L; ++k) { const int j = lpos - k; need = std::min (need, lgain[j < 0 ? j + kMaxLook : j]); }
                { const int o = lpos - L; limSum += need - lbox[o < 0 ? o + kMaxLook : o]; }
                lbox[lpos] = need;
                const double boxed = limSum / L;
                gr = boxed < gr ? boxed : gr + (boxed - gr) * limRelK;
                grHold = std::min (grHold, gr);
                const int rp = (lpos + kMaxLook - (L - 1)) % kMaxLook;
                for (int c = 0; c < kMaxCh; ++c)
                {
                    double y = 0.0;
                    ldel[c][lpos] = c < nc ? fr[c] : 0.0;
                    if (c < nc)
                    {
                        y = ldel[c][rp] * gr;
                        mpk[c] = std::max (mpk[c], std::abs (y));
                    }
                    outBlk[i][c] = y;
                }
                lpos = (lpos + 1) % kMaxLook;
            }
        }

        // ------------------------------------------------------------------------------------------ the view
        void fillView (View& v)
        {
            int n = 0, alive = 0, voices = 0;
            for (const auto& a : ag)
            {
                if (a.state != 1) continue;
                ++alive;
                v.x[n] = (float) a.x; v.y[n] = (float) a.y; v.lv[n] = (float) a.alive; v.kind[n] = (unsigned char) a.kind; v.voiced[n] = a.voice >= 0 ? 1 : 0;
                ++n;
            }
            for (const auto& V : voice) voices += V.live ? 1 : 0;
            v.n = n; v.alive = alive; v.voices = voices;
            // the mass as a cloud: per direction, how much is there (agents' presence and loudness), where it sits
            for (int q = 0; q < kSectors; ++q)
            {
                double l = 0.0, w = 0.0, sx = 0.0, sy = 0.0, dd = 0.0;
                for (int k = 0; k < kNumKinds; ++k)
                {
                    const MassIn& m = mIn[k][q];
                    if (m.count < 1.0e-4) continue;
                    l += m.count; w += m.count; dd += m.count * mDist[k][q];
                    sx += m.count * std::sin (mAz[k][q]); sy += m.count * std::cos (mAz[k][q]);
                }
                v.cloudLvl[q] = (float) l;
                v.cloudAz[q] = (float) (w > 0.0 ? std::atan2 (sx, sy) : q * kTau / kSectors - kPi);
                v.cloudDist[q] = (float) (w > 0.0 ? dd / w : 0.0);
            }
            for (int c = 0; c < kMaxCh; ++c) { v.peak[c] = (float) mpk[c]; mpk[c] = 0.0; }
            v.gr = (float) grHold; grHold = 1.0;
            v.fmt = fmt; v.gate = (float) gate; v.agit = (float) agE; v.action = aType; v.actionProg = aType >= 0 ? (float) (aT / std::max (0.1, aDur)) : 0.0f;
            v.actions = actions; v.behaviour = s.behav; v.ax = (float) ax; v.ay = (float) ay;
        }
    };
}
