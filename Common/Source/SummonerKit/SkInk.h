#pragma once

// Summoner Kit "Ink": an opt-in animated backdrop look.
//
//   - Bloom:   a macro ink explosion (white-hot core, amber body, fibrous
//              tendrils that curl at the tips, drifting sparks, decay).
//   - Lorenz:  the butterfly attractor as gold / amber particle trails with
//              bright heads, slowly orbited by the camera.
//   - Marble:  a slow, swirling flow-field backdrop (marbled ink).
//   - HUD:     thin monospace readouts and equation lines, restrained gold.
//
// Two layers in one header:
//   1. The simulation core (namespace ink, plain C++17, no JUCE). Fixed-size
//      buffers, nothing allocates after construction, everything is
//      deterministic from its seed. Define SK_INK_CORE_ONLY before including
//      to get just this part (offline tests: g++ -std=c++17 -DSK_INK_CORE_ONLY).
//   2. The JUCE layer (ink::Palette, glow sprites, drawBloom / drawLorenz /
//      drawMarble / drawHudText, and the ink::Backdrop component).
//
// Nothing in the kit includes this file: a plugin that wants the look includes
// it and adds a Backdrop (or calls the draw functions from its own paint()).
// All UI calls (trigger(), setters) belong on the message thread.

#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>

namespace ink
{
    //==========================================================================
    // Small maths
    constexpr float kPi = 3.14159265358979f;
    constexpr float kTwoPi = 6.28318530717959f;

    inline float clampf (float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
    inline float lerpf (float a, float b, float t) { return a + (b - a) * t; }
    inline float smooth01 (float t) { return t * t * (3.0f - 2.0f * t); }
    inline bool finitef (float v) { return std::isfinite (v); }

    struct Pt { float x = 0, y = 0; };
    struct V3 { float x = 0, y = 0, z = 0; };

    // Deterministic generator (xorshift32 seeded through a splitmix step).
    struct Rng
    {
        uint32_t s = 0x9e3779b9u;
        explicit Rng (uint32_t seed = 1) { setSeed (seed); }
        void setSeed (uint32_t seed)
        {
            uint32_t z = seed + 0x9e3779b9u;
            z = (z ^ (z >> 16)) * 0x85ebca6bu;
            z = (z ^ (z >> 13)) * 0xc2b2ae35u;
            z ^= z >> 16;
            s = z != 0 ? z : 0x6d2b79f5u;
        }
        uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }       // [0, 1)
        float bi() { return uni() * 2.0f - 1.0f; }                                 // [-1, 1)
        float range (float a, float b) { return a + (b - a) * uni(); }
        float gauss() { return (uni() + uni() + uni() + uni() - 2.0f) * 1.2247f; } // cheap, ~unit variance
    };

    // Value noise: hash of the lattice, smoothstep blend. Range [0, 1].
    inline float hash2 (int x, int y, uint32_t seed)
    {
        uint32_t h = (uint32_t) x * 0x27d4eb2du ^ (uint32_t) y * 0x165667b1u ^ seed * 0x9e3779b1u;
        h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
        return (float) (h >> 8) * (1.0f / 16777216.0f);
    }

    inline float noise2 (float x, float y, uint32_t seed)
    {
        const float fx = std::floor (x), fy = std::floor (y);
        const int ix = (int) fx, iy = (int) fy;
        const float tx = smooth01 (x - fx), ty = smooth01 (y - fy);
        const float a = hash2 (ix, iy, seed), b = hash2 (ix + 1, iy, seed);
        const float c = hash2 (ix, iy + 1, seed), d = hash2 (ix + 1, iy + 1, seed);
        return lerpf (lerpf (a, b, tx), lerpf (c, d, tx), ty);
    }

    inline float fbm2 (float x, float y, uint32_t seed, int octaves = 2)
    {
        float sum = 0, amp = 0.5f, norm = 0;
        for (int o = 0; o < octaves; ++o)
        {
            sum += amp * noise2 (x, y, seed + (uint32_t) o * 101u);
            norm += amp; amp *= 0.5f;
            const float nx = x * 1.97f + y * 0.31f, ny = y * 1.97f - x * 0.31f;   // rotate between octaves
            x = nx + 11.3f; y = ny + 7.1f;
        }
        return sum / norm;
    }

    //==========================================================================
    // Particles: a fixed pool. Dead particles are removed by swapping in the
    // last one, so the live ones are always [0, count()).
    template <int N>
    struct ParticlePool
    {
        static constexpr int kMax = N;
        struct P { float x, y, vx, vy, age, life, size, heat; };

        P p[N];
        int n = 0;

        void clear() { n = 0; }
        int count() const { return n; }
        const P& operator[] (int i) const { return p[i]; }

        // Returns false (and drops it) when the pool is full.
        bool emit (float x, float y, float vx, float vy, float life, float size, float heat)
        {
            if (n >= N || life <= 0.0f) return false;
            p[n++] = { x, y, vx, vy, 0.0f, life, size, heat };
            return true;
        }

        // drag: 1/s velocity loss; gravity: units/s^2 on y (down positive);
        // flowFn(x, y, &fx, &fy): an optional velocity field mixed in by flowAmt.
        template <typename Flow>
        void step (float dt, float drag, float gravity, Flow&& flowFn, float flowAmt)
        {
            const float k = std::exp (-drag * dt);
            for (int i = 0; i < n;)
            {
                P& q = p[i];
                q.age += dt;
                if (q.age >= q.life || ! finitef (q.x + q.y))
                {
                    p[i] = p[--n];
                    continue;
                }
                float fx = 0, fy = 0;
                if (flowAmt != 0.0f) flowFn (q.x, q.y, fx, fy);
                q.vx = q.vx * k + fx * flowAmt * dt;
                q.vy = q.vy * k + (fy * flowAmt + gravity) * dt;
                q.x += q.vx * dt;
                q.y += q.vy * dt;
                ++i;
            }
        }

        void step (float dt, float drag, float gravity = 0.0f)
        {
            step (dt, drag, gravity, [] (float, float, float&, float&) {}, 0.0f);
        }

        // 0..1: fades in over the first 10% and out over the last 40% of life.
        static float fade (const P& q)
        {
            const float t = q.age / q.life;
            return clampf (t * 10.0f, 0.0f, 1.0f) * clampf ((1.0f - t) * 2.5f, 0.0f, 1.0f);
        }
    };

    using Particles = ParticlePool<256>;

    //==========================================================================
    // Marble: a slow, swirling domain-warped noise field. Coordinates are
    // normalised (0..1 across the shorter side); t is seconds.
    struct Marble
    {
        struct Params
        {
            float scale = 2.6f;       // features across the short side
            float speed = 0.035f;     // drift, field units per second
            float swirl = 1.7f;       // domain-warp strength (marbling)
            float contrast = 1.25f;   // vein sharpness
            float level = 0.42f;      // overall density 0..1
            uint32_t seed = 1;
        };

        Params p;

        void set (const Params& np) { p = np; p.scale = clampf (p.scale, 0.2f, 20.0f); p.swirl = clampf (p.swirl, 0.0f, 6.0f);
                                      p.contrast = clampf (p.contrast, 0.1f, 6.0f); p.level = clampf (p.level, 0.0f, 1.0f); }

        // Intensity 0..1 at (x, y).
        float sample (float x, float y, float t) const
        {
            const float sx = x * p.scale, sy = y * p.scale, d = t * p.speed * p.scale;
            const float qx = fbm2 (sx + d, sy - 0.7f * d, p.seed);
            const float qy = fbm2 (sx + 5.2f - 0.6f * d, sy + 1.3f + d, p.seed + 7u);
            const float w = p.swirl;
            const float v = fbm2 (sx + w * qx + 1.7f + 0.3f * d, sy + w * qy + 9.2f, p.seed + 13u);
            // fold into veins: brightest where v crosses the middle
            // (value-noise fbm bunches around 0.5, so spread it first)
            const float vein = 1.0f - std::fabs (clampf ((v - 0.5f) * 3.2f, -1.0f, 1.0f));
            const float c = std::pow (vein, 1.5f * p.contrast);
            const float body = smooth01 (clampf ((qx - 0.25f) * 2.0f, 0.0f, 1.0f));      // broad soft clouds
            return clampf ((c * (0.45f + 0.55f * body) + 0.18f * body) * (0.3f + 1.3f * p.level), 0.0f, 1.0f);
        }

        // Divergence-free swirl velocity (curl of a noise potential), units/s.
        void flow (float x, float y, float t, float& fx, float& fy) const
        {
            const float e = 0.04f, s = p.scale * 0.7f, d = t * p.speed * p.scale;
            const auto pot = [&] (float a, float b) { return noise2 (a * s + d, b * s - d * 0.5f, p.seed + 31u); };
            const float dy = (pot (x, y + e) - pot (x, y - e)) / (2.0f * e);
            const float dx = (pot (x + e, y) - pot (x - e, y)) / (2.0f * e);
            const float k = 0.08f * (0.5f + p.swirl * 0.3f);
            fx = dy * k; fy = -dx * k;
        }

        // Fills dst[w * h] with intensities. aspect = width / height of the area;
        // the grid spans x 0..aspect, y 0..1 (or x 0..1, y 0..1/aspect if aspect < 1).
        void render (float* dst, int w, int h, float t, float aspect) const
        {
            if (w <= 0 || h <= 0) return;
            const float ax = aspect >= 1.0f ? aspect : 1.0f, ay = aspect >= 1.0f ? 1.0f : 1.0f / std::max (aspect, 0.01f);
            for (int j = 0; j < h; ++j)
            {
                const float y = (j + 0.5f) / (float) h * ay;
                for (int i = 0; i < w; ++i)
                    dst[j * w + i] = sample ((i + 0.5f) / (float) w * ax, y, t);
            }
        }
    };

    //==========================================================================
    // Lorenz: several heads integrated with RK4 at a fixed step, each leaving
    // a fading trail. Read the trails through project() for screen space.
    struct Lorenz
    {
        static constexpr int kMaxHeads = 8;
        static constexpr int kMaxTrail = 384;

        struct Params
        {
            float sigma = 10.0f, rho = 28.0f, beta = 8.0f / 3.0f;
            float speed = 1.0f;       // 1 = about one wing loop per second
            float chaos = 0.15f;      // 0 = heads ride together, 1 = scattered, jittery
            int heads = 5;            // 1..kMaxHeads
            int trail = 300;          // points per trail, 8..kMaxTrail
            float camSpeed = 0.12f;   // rad/s of camera phase
            float camSway = 0.55f;    // >0: yaw swings +-camSway (keeps the butterfly); 0: full spin
            float tilt = 0.18f;       // view elevation (rad); 0 = straight at the x-z wings
        };

        Params p;

        void set (const Params& np)
        {
            p = np;
            p.sigma = clampf (p.sigma, 0.1f, 40.0f);
            p.rho = clampf (p.rho, 0.5f, 80.0f);
            p.beta = clampf (p.beta, 0.05f, 10.0f);
            p.speed = clampf (p.speed, 0.0f, 8.0f);
            p.chaos = clampf (p.chaos, 0.0f, 1.0f);
            p.heads = std::max (1, std::min (kMaxHeads, p.heads));
            p.trail = std::max (8, std::min (kMaxTrail, p.trail));
            p.tilt = clampf (p.tilt, -1.4f, 1.4f);
        }

        // Starts every head near one point of the attractor and pre-fills trails.
        void reset (uint32_t seed)
        {
            rng.setSeed (seed);
            camPhase = rng.uni() * kTwoPi;
            V3 base { 1.0f + rng.bi(), 1.0f + rng.bi(), p.rho * 0.7f + rng.bi() };
            for (int k = 0; k < 400; ++k) base = rk4 (base, kH);          // settle on the attractor
            const float spread = 0.02f + p.chaos * 1.5f;
            for (int h = 0; h < kMaxHeads; ++h)
                st[h] = { base.x + rng.gauss() * spread, base.y + rng.gauss() * spread, base.z + rng.gauss() * spread };
            wr = 0; filled = 0; acc = 0; time = 0; stepCount = 0;
            for (int k = 0; k < kMaxTrail * kPush; ++k) integrateOne();   // fill the trails
            updateCamera();
        }

        // Advance by dt seconds of wall time.
        void step (float dt)
        {
            dt = clampf (dt, 0.0f, 0.25f);
            time += dt;
            acc += dt * p.speed * kTimeScale;
            int budget = 400;                                  // never spiral on a long stall
            while (acc >= kH && budget-- > 0) { integrateOne(); acc -= kH; }
            if (budget <= 0) acc = 0;
            updateCamera();
        }

        int heads() const { return p.heads; }
        int trailLength() const { return std::min (filled, p.trail); }
        // i = 0 is the newest point.
        const V3& point (int h, int i) const { return tr[h][(wr - 1 - i + kMaxTrail * 2) % kMaxTrail]; }
        const V3& head (int h) const { return st[h]; }
        V3 velocity (int h) const { return deriv (st[h]); }
        float yaw() const { return camYaw; }

        // To normalised screen space: about [-0.8, 0.8] x [-0.95, 0.95], y down.
        Pt project (const V3& q) const
        {
            const float zc = 0.88f * p.rho;
            const float x = q.x, y = q.y, z = q.z - zc;
            const float xr = camC * x - camS * y, yr = camS * x + camC * y;
            const float s = 1.1f / std::max (p.rho, 4.0f);
            return { xr * s, (-(z * tiltC) + yr * tiltS) * s };
        }

    private:
        static constexpr float kH = 0.004f;          // RK4 step (Lorenz time)
        static constexpr int kPush = 2;              // steps between trail points
        static constexpr float kTimeScale = 0.75f;   // Lorenz time per second at speed 1

        V3 st[kMaxHeads];
        V3 tr[kMaxHeads][kMaxTrail];
        int wr = 0, filled = 0, stepCount = 0;
        float acc = 0, time = 0, camPhase = 0, camYaw = 0, camC = 1, camS = 0, tiltC = 1, tiltS = 0;
        Rng rng { 1 };

        V3 deriv (const V3& v) const
        {
            return { p.sigma * (v.y - v.x), v.x * (p.rho - v.z) - v.y, v.x * v.y - p.beta * v.z };
        }

        V3 rk4 (const V3& v, float h) const
        {
            const V3 k1 = deriv (v);
            const V3 k2 = deriv ({ v.x + 0.5f * h * k1.x, v.y + 0.5f * h * k1.y, v.z + 0.5f * h * k1.z });
            const V3 k3 = deriv ({ v.x + 0.5f * h * k2.x, v.y + 0.5f * h * k2.y, v.z + 0.5f * h * k2.z });
            const V3 k4 = deriv ({ v.x + h * k3.x, v.y + h * k3.y, v.z + h * k3.z });
            const float s = h / 6.0f;
            return { v.x + s * (k1.x + 2 * k2.x + 2 * k3.x + k4.x),
                     v.y + s * (k1.y + 2 * k2.y + 2 * k3.y + k4.y),
                     v.z + s * (k1.z + 2 * k2.z + 2 * k3.z + k4.z) };
        }

        void integrateOne()
        {
            const float kick = p.chaos * p.chaos * 0.06f;
            const float lim = 20.0f * std::max (p.rho, 4.0f) + 100.0f;
            for (int h = 0; h < p.heads; ++h)
            {
                V3 v = rk4 (st[h], kH);
                if (kick > 0.0f) { v.x += rng.gauss() * kick; v.y += rng.gauss() * kick; }
                if (! finitef (v.x + v.y + v.z) || std::fabs (v.x) > lim || std::fabs (v.y) > lim || std::fabs (v.z) > lim)
                    v = { 1.0f + rng.bi(), 1.0f + rng.bi(), p.rho * 0.7f };   // respawn
                st[h] = v;
            }
            if (++stepCount >= kPush)
            {
                stepCount = 0;
                for (int h = 0; h < kMaxHeads; ++h) tr[h][wr] = st[h < p.heads ? h : 0];
                wr = (wr + 1) % kMaxTrail;
                filled = std::min (filled + 1, kMaxTrail);
            }
        }

        void updateCamera()
        {
            const float ph = camPhase + time * p.camSpeed;
            camYaw = p.camSway > 0.0f ? p.camSway * std::sin (ph) : std::fmod (ph, kTwoPi);
            camC = std::cos (camYaw); camS = std::sin (camYaw);
            tiltC = std::cos (p.tilt); tiltS = std::sin (p.tilt);
        }
    };

    //==========================================================================
    // Bloom: one ink explosion. Unit space: 1 = the bloom's full radius,
    // centred on (0, 0). Tendril paths are evaluated on demand (no state per
    // point), so a bloom costs a few microseconds to step.
    struct Bloom
    {
        static constexpr int kMaxTendrils = 96;
        static constexpr int kPts = 14;      // points per tendril path
        static constexpr int kLobes = 9;

        struct Params
        {
            float energy = 1.0f;    // 0..1.5: size, brightness, spark count
            float hue = 0.0f;       // -1 (red-orange) .. +1 (gold), stays in amber
            float radius = 0.32f;   // fraction of the host's short side (the renderer uses it)
            float life = 2.8f;      // seconds
            float curl = 1.0f;      // tip curling 0..2
            int tendrils = 72;      // up to kMaxTendrils
        };

        struct Tendril { float angle, len, curlDir, curlAmt, wob, width, alpha, hot; uint32_t nseed; };
        struct Lobe { float angle, dist, size, rot, dark; };

        Params p;
        float age = 0, env = 0, grow = 0, heat = 0;
        bool active = false;
        ParticlePool<96> sparks;

        void start (const Params& np, uint32_t seed)
        {
            p = np;
            p.energy = clampf (p.energy, 0.0f, 1.5f);
            p.hue = clampf (p.hue, -1.0f, 1.0f);
            p.radius = clampf (p.radius, 0.02f, 2.0f);
            p.life = clampf (p.life, 0.3f, 20.0f);
            p.curl = clampf (p.curl, 0.0f, 2.0f);
            p.tendrils = std::max (0, std::min (kMaxTendrils, p.tendrils));
            rng.setSeed (seed);
            baseSeed = seed;
            age = 0; env = 0; grow = 0; heat = 1; active = true;
            twist = rng.bi() * 0.35f;

            for (int i = 0; i < p.tendrils; ++i)
            {
                Tendril& t = td[i];
                t.angle = (i + rng.uni() * 0.9f) / (float) std::max (1, p.tendrils) * kTwoPi;
                t.len = rng.range (0.45f, 1.0f) * (rng.uni() < 0.15f ? 1.25f : 1.0f);
                t.curlDir = rng.uni() < 0.5f ? -1.0f : 1.0f;
                t.curlAmt = rng.range (0.3f, 1.0f);
                t.wob = rng.range (0.6f, 1.6f);
                t.width = rng.range (0.5f, 1.6f);
                t.alpha = rng.range (0.35f, 1.0f);
                t.hot = rng.uni();
                t.nseed = rng.next();
            }
            for (int i = 0; i < kLobes; ++i)
                lb[i] = { (i + rng.uni()) / (float) kLobes * kTwoPi, rng.range (0.12f, 0.38f), rng.range (0.38f, 0.62f),
                          rng.uni() * kTwoPi, rng.uni() };

            sparks.clear();
            const int ns = (int) (14.0f + 50.0f * std::min (1.0f, p.energy));
            for (int i = 0; i < ns; ++i)
            {
                const float a = rng.uni() * kTwoPi, sp = rng.range (0.25f, 1.6f) * (0.5f + 0.5f * p.energy);
                const float r0 = rng.range (0.02f, 0.25f);
                sparks.emit (std::cos (a) * r0, std::sin (a) * r0, std::cos (a) * sp, std::sin (a) * sp,
                             rng.range (0.5f, 1.0f) * p.life * 0.7f, rng.range (0.004f, 0.022f), rng.uni());
            }
        }

        void step (float dt)
        {
            if (! active) return;
            dt = clampf (dt, 0.0f, 0.25f);
            age += dt;
            const float tl = age / p.life;
            env = clampf (age / 0.06f, 0.0f, 1.0f) * clampf (1.0f - tl, 0.0f, 1.0f) * std::exp (-1.6f * tl);
            grow = (1.0f - std::exp (-age * 5.0f)) * (0.82f + 0.18f * tl);
            heat = std::exp (-age * 2.2f) * 0.75f + 0.25f * env;
            // a slow trickle of fine embers while the core is hot
            if (heat > 0.3f && rng.uni() < dt * 30.0f * p.energy)
            {
                const float a = rng.uni() * kTwoPi, sp = rng.range (0.05f, 0.35f);
                sparks.emit (std::cos (a) * 0.1f, std::sin (a) * 0.1f, std::cos (a) * sp, std::sin (a) * sp,
                             rng.range (0.6f, 1.6f), rng.range (0.003f, 0.01f), 0.8f);
            }
            const uint32_t fs = baseSeed;
            const float t = age;
            sparks.step (dt, 1.4f, -0.02f, [fs, t] (float x, float y, float& fx, float& fy)
            {
                fx = noise2 (x * 3.0f + t * 0.3f, y * 3.0f, fs) - 0.5f;
                fy = noise2 (x * 3.0f, y * 3.0f - t * 0.3f, fs + 3u) - 0.5f;
            }, 0.9f);
            if (age >= p.life) { active = false; sparks.clear(); }
        }

        bool alive() const { return active; }
        int tendrilCount() const { return p.tendrils; }
        const Tendril& tendril (int i) const { return td[i]; }
        const Lobe& lobe (int i) const { return lb[i]; }
        float swirl() const { return twist * grow; }

        // Writes kPts points (x, y pairs, unit space) into xy; returns how many.
        int tendrilPath (int i, float* xy) const
        {
            const Tendril& t = td[i];
            const float L = t.len * grow * (0.6f + 0.4f * std::min (1.0f, p.energy));
            const float seg = L * 0.78f / (float) (kPts - 1);
            float a = t.angle + twist * grow, h = a;
            float x = std::cos (a) * 0.18f * grow, y = std::sin (a) * 0.18f * grow;
            for (int k = 0; k < kPts; ++k)
            {
                xy[k * 2] = x; xy[k * 2 + 1] = y;
                const float s = (float) k / (float) (kPts - 1);
                const float n = noise2 (s * 3.0f + (float) (t.nseed & 255u), age * 0.6f, t.nseed) - 0.5f;
                h += n * 0.55f * t.wob + t.curlDir * t.curlAmt * p.curl * s * s * s * (0.6f + grow) * 0.9f;
                x += std::cos (h) * seg;
                y += std::sin (h) * seg;
            }
            return kPts;
        }

    private:
        Tendril td[kMaxTendrils];
        Lobe lb[kLobes];
        Rng rng { 1 };
        uint32_t baseSeed = 1;
        float twist = 0;
    };
}

//==============================================================================
// JUCE layer
#ifndef SK_INK_CORE_ONLY

#include <juce_gui_basics/juce_gui_basics.h>
#include "Grimoire.h"

namespace ink
{
    //==========================================================================
    // Palette. stops[] is the marble / ink density ramp (low -> high).
    struct Palette
    {
        juce::Colour bg;          // background fill
        juce::Colour stops[5];    // density ramp for Marble
        juce::Colour deep;        // bloom body (darkest ink)
        juce::Colour amber;       // bloom body / tendrils
        juce::Colour gold;        // trails, bright tendrils
        juce::Colour hot;         // near-white core
        juce::Colour hud;         // HUD values
        juce::Colour hudDim;      // HUD labels, rules
        bool light = false;       // true: dark ink on a light ground

        // Ember gold on black (the Lorenz look).
        static Palette ember (juce::Colour background = juce::Colour (0xff070506))
        {
            Palette p;
            p.bg = background;
            p.stops[0] = background;
            p.stops[1] = background.interpolatedWith (juce::Colour (0xff3a1a08), 0.55f);
            p.stops[2] = juce::Colour (0xff5e2a0c);
            p.stops[3] = juce::Colour (0xffa4521a);
            p.stops[4] = juce::Colour (0xffe0a048);
            p.deep = juce::Colour (0xff6a2408);
            p.amber = juce::Colour (0xffd2641c);
            p.gold = juce::Colour (0xffe8b25a);
            p.hot = juce::Colour (0xfffff4dc);
            p.hud = juce::Colour (0xffd8b878);
            p.hudDim = juce::Colour (0xff8a7552);
            return p;
        }

        // Warm gold light ground with burnt-orange ink (the macro photos).
        static Palette warmLight()
        {
            Palette p;
            p.bg = juce::Colour (0xfff5d58c);
            p.stops[0] = p.bg;
            p.stops[1] = juce::Colour (0xfff0c36c);
            p.stops[2] = juce::Colour (0xffe6a24a);
            p.stops[3] = juce::Colour (0xffc66a26);
            p.stops[4] = juce::Colour (0xff8a3412);
            p.deep = juce::Colour (0xff8c2c0c);
            p.amber = juce::Colour (0xffd85a14);
            p.gold = juce::Colour (0xffe88a2c);
            p.hot = juce::Colour (0xfffffbe8);
            p.hud = juce::Colour (0xff5a2a10);
            p.hudDim = juce::Colour (0xff9a6a3a);
            p.light = true;
            return p;
        }

        // Ember, seated in the current UI style: Grimoire's soot and bone, or
        // the Classic brown-black and brass.
        static Palette forStyle()
        {
            if (grimoire::on())
            {
                auto p = ember (juce::Colour (0xff0b0709).interpolatedWith (grimoire::col::bg, 0.5f));
                p.hud = grimoire::col::bone.brighter (0.15f);
                p.hudDim = grimoire::col::muted.withMultipliedBrightness (0.8f);
                return p;
            }
            auto p = ember (juce::Colour (0xff0c0a07));
            p.hud = juce::Colour (0xffc8a15a).brighter (0.1f);
            p.hudDim = juce::Colour (0xff9b8f78).withMultipliedBrightness (0.85f);
            return p;
        }

        // hue -1..1 -> a small rotation inside the amber range.
        static juce::Colour shift (juce::Colour c, float hue) { return hue == 0.0f ? c : c.withRotatedHue (hue * 0.035f); }

        juce::Colour ramp (float v) const
        {
            v = clampf (v, 0.0f, 1.0f) * 4.0f;
            const int i = std::min (3, (int) v);
            return stops[i].interpolatedWith (stops[i + 1], v - (float) i);
        }
    };

    //==========================================================================
    // Glow sprites: white alpha masks rendered once, tinted when drawn by
    // drawImage(..., fillAlphaChannelWithCurrentBrush = true).
    struct Sprites
    {
        juce::Image glow;   // soft radial falloff
        juce::Image fur;    // a disc of fine radial fibres (the ink body)

        void build (int glowSize = 64, int furSize = 256)
        {
            if (glow.isValid() && glow.getWidth() == glowSize && fur.isValid() && fur.getWidth() == furSize) return;
            glow = makeGlow (glowSize);
            fur = makeFur (furSize, 7u);
        }

        static juce::Image makeGlow (int size)
        {
            juce::Image img (juce::Image::ARGB, size, size, true);
            juce::Graphics g (img);
            const float c = size * 0.5f;
            juce::ColourGradient gr (juce::Colours::white, c, c, juce::Colours::white.withAlpha (0.0f), c + c, c, true);
            gr.addColour (0.18, juce::Colours::white.withAlpha (0.62f));
            gr.addColour (0.45, juce::Colours::white.withAlpha (0.20f));
            gr.addColour (0.75, juce::Colours::white.withAlpha (0.05f));
            g.setGradientFill (gr);
            g.fillEllipse (0.0f, 0.0f, (float) size, (float) size);
            return img;
        }

        static juce::Image makeFur (int size, uint32_t seed)
        {
            juce::Image img (juce::Image::ARGB, size, size, true);
            juce::Graphics g (img);
            const float c = size * 0.5f;
            juce::ColourGradient gr (juce::Colours::white.withAlpha (0.85f), c, c, juce::Colours::white.withAlpha (0.0f), c + c * 0.72f, c, true);
            gr.addColour (0.55, juce::Colours::white.withAlpha (0.55f));
            g.setGradientFill (gr);
            g.fillEllipse (c * 0.28f, c * 0.28f, c * 1.44f, c * 1.44f);
            Rng r (seed);
            for (int i = 0; i < 640; ++i)
            {
                const float a = r.uni() * kTwoPi, r0 = r.range (0.15f, 0.55f) * c, len = r.range (0.2f, 0.45f) * c;
                const float bend = r.bi() * 0.25f;
                juce::Path p;
                p.startNewSubPath (c + std::cos (a) * r0, c + std::sin (a) * r0);
                p.quadraticTo (c + std::cos (a + bend * 0.5f) * (r0 + len * 0.5f), c + std::sin (a + bend * 0.5f) * (r0 + len * 0.5f),
                               c + std::cos (a + bend) * (r0 + len), c + std::sin (a + bend) * (r0 + len));
                g.setColour (juce::Colours::white.withAlpha (r.range (0.08f, 0.3f)));
                g.strokePath (p, juce::PathStrokeType (r.range (0.5f, 1.4f)));
            }
            return img;
        }
    };

    // Tinted sprite at (cx, cy) with the given radius.
    inline void glow (juce::Graphics& g, const juce::Image& sprite, float cx, float cy, float radius, juce::Colour c)
    {
        if (radius < 0.5f || c.getAlpha() == 0 || ! sprite.isValid()) return;
        g.setColour (c);
        g.drawImage (sprite, juce::Rectangle<float> (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f),
                     juce::RectanglePlacement::stretchToFit, true);
    }

    // Rotated, tinted sprite (fur layers).
    inline void glowRotated (juce::Graphics& g, const juce::Image& sprite, float cx, float cy, float radius, float angle, juce::Colour c)
    {
        if (radius < 0.5f || c.getAlpha() == 0 || ! sprite.isValid()) return;
        const float s = radius * 2.0f / (float) sprite.getWidth();
        g.setColour (c);
        g.drawImageTransformed (sprite, juce::AffineTransform::translation (-sprite.getWidth() * 0.5f, -sprite.getHeight() * 0.5f)
                                            .scaled (s).rotated (angle).translated (cx, cy), true);
    }

    // Gradient glow without a sprite (for a one-off; sprites are cheaper).
    inline void glow (juce::Graphics& g, juce::Point<float> c, float radius, juce::Colour col)
    {
        if (radius < 0.5f) return;
        juce::ColourGradient gr (col, c.x, c.y, col.withAlpha (0.0f), c.x + radius, c.y, true);
        gr.addColour (0.3, col.withMultipliedAlpha (0.45f));
        g.setGradientFill (gr);
        g.fillEllipse (c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f);
    }

    //==========================================================================
    // Quality: 0 = full .. 3 = cheapest. The draw functions read it.
    struct Quality
    {
        int level = 0;
        float tendrilFrac() const { static const float f[] = { 1.0f, 0.75f, 0.5f, 0.32f }; return f[juce::jlimit (0, 3, level)]; }
        int furLayers() const { static const int f[] = { 2, 2, 1, 1 }; return f[juce::jlimit (0, 3, level)]; }
        int trailStride() const { return 1 + juce::jlimit (0, 3, level); }
        int marbleCell() const { static const int c[] = { 9, 12, 16, 22 }; return c[juce::jlimit (0, 3, level)]; }
        bool sparkGlow() const { return level < 2; }
    };

    //==========================================================================
    // Marble into an image (cells x rows), drawn stretched (smooth upscaling).
    // buf must hold w * h floats; img is (re)made at w x h only when the size
    // changes.
    inline void renderMarbleImage (juce::Image& img, float* buf, int w, int h, const Marble& m, float t, float aspect, const Palette& pal)
    {
        if (w <= 0 || h <= 0) return;
        if (! img.isValid() || img.getWidth() != w || img.getHeight() != h)
            img = juce::Image (juce::Image::RGB, w, h, false);
        m.render (buf, w, h, t, aspect);
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i)
                bd.setPixelColour (i, j, pal.ramp (buf[j * w + i]));
    }

    inline void drawMarble (juce::Graphics& g, const juce::Image& img, juce::Rectangle<float> area, float opacity = 1.0f)
    {
        if (! img.isValid()) return;
        g.saveState();
        g.setOpacity (juce::jlimit (0.0f, 1.0f, opacity));
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImage (img, area, juce::RectanglePlacement::stretchToFit);
        g.restoreState();
    }

    //==========================================================================
    // Lorenz trails: each trail is cut into a few chunks stroked with fading
    // alpha (cheap polylines), with a dusting of grains along it and a glow
    // sprite on each head. `level` scales everything's alpha.
    inline void drawLorenz (juce::Graphics& g, const Lorenz& lz, juce::Rectangle<float> area, const Palette& pal,
                            const Sprites& sp, Quality q = {}, float level = 1.0f, juce::Path* scratch = nullptr)
    {
        const float sc = std::min (area.getWidth() * 0.45f, area.getHeight() * 0.5f);
        if (sc < 12.0f || level <= 0.0f) return;
        const float cx = area.getCentreX(), cy = area.getCentreY();
        const int n = lz.trailLength(), stride = q.trailStride();
        const int chunks = juce::jlimit (3, 10, n / (24 * stride));
        juce::Path local;
        juce::Path& path = scratch != nullptr ? *scratch : local;
        const float lw = juce::jlimit (0.6f, 1.6f, sc / 260.0f);

        // one stroke per age chunk for all heads: newest gold, tails amber
        for (int c = chunks - 1; c >= 0; --c)
        {
            const int i0 = c * n / chunks, i1 = std::min (n - 1, (c + 1) * n / chunks + stride);
            path.clear();
            for (int h = 0; h < lz.heads(); ++h)
                for (int i = i0; i <= i1; i += stride)
                {
                    const Pt pt = lz.project (lz.point (h, i));
                    const float x = cx + pt.x * sc, y = cy + pt.y * sc;
                    if (i == i0) path.startNewSubPath (x, y); else path.lineTo (x, y);
                }
            const float age = (float) c / (float) chunks;
            const float a = level * (1.0f - age) * (1.0f - age) * 0.75f;
            g.setColour (pal.gold.interpolatedWith (pal.amber, age).withAlpha (a));
            g.strokePath (path, juce::PathStrokeType (lw * (1.0f - 0.5f * age), juce::PathStrokeType::beveled));
        }

        for (int h = 0; h < lz.heads(); ++h)
        {
            // grains: a dusty halo along the trail, jittered by a fixed hash
            const int gstep = 4 * stride;
            for (int i = 0; i < n; i += gstep)
            {
                const Pt pt = lz.project (lz.point (h, i));
                const float j1 = hash2 (i, h, 77u) - 0.5f, j2 = hash2 (h, i, 91u) - 0.5f;
                const float spread = 6.0f * lw * (0.3f + (float) i / (float) n);
                const float age = (float) i / (float) n;
                g.setColour (pal.gold.withAlpha (level * (1.0f - age) * 0.55f * (0.4f + hash2 (i, h, 5u))));
                g.fillRect (cx + pt.x * sc + j1 * spread, cy + pt.y * sc + j2 * spread, lw, lw);
            }

            const Pt hp = lz.project (lz.head (h));
            const float hx = cx + hp.x * sc, hy = cy + hp.y * sc;
            glow (g, sp.glow, hx, hy, 14.0f * lw * 1.4f, pal.amber.withAlpha (0.55f * level));
            glow (g, sp.glow, hx, hy, 5.0f * lw * 1.4f, pal.hot.withAlpha (0.9f * level));
        }
    }

    //==========================================================================
    // One bloom at a pixel centre with a pixel radius.
    inline void drawBloom (juce::Graphics& g, const Bloom& b, juce::Point<float> centre, float radius, const Palette& pal,
                           const Sprites& sp, Quality q = {}, juce::Path* scratch = nullptr)
    {
        if (! b.alive() || radius < 3.0f || b.env <= 0.001f) return;
        const float e = b.env, hue = b.p.hue;
        const juce::Colour deep = Palette::shift (pal.deep, hue), amber = Palette::shift (pal.amber, hue),
                           gold = Palette::shift (pal.gold, hue);
        const float R = radius * b.grow;
        const float cx = centre.x, cy = centre.y;

        // body: fibrous fur layers, lobes for the marbled mass
        const int layers = q.furLayers();
        for (int l = 0; l < layers; ++l)
        {
            const float rr = R * (1.05f - 0.22f * (float) l);
            const juce::Colour c = (l == 0 ? deep : (l == 1 ? amber : gold)).withAlpha (e * (l == 0 ? 0.85f : 0.55f));
            glowRotated (g, sp.fur, cx, cy, rr, b.swirl() + (float) l * 1.3f, c);
        }
        if (radius > 24.0f && q.level < 2)
            for (int i = 0; i < Bloom::kLobes; i += 1 + q.level)
            {
                const auto& L = b.lobe (i);
                const float d = L.dist * R, a = L.angle + b.swirl();
                const juce::Colour c = deep.interpolatedWith (amber, L.dark).withAlpha (e * 0.35f);
                glow (g, sp.glow, cx + std::cos (a) * d, cy + std::sin (a) * d, L.size * R, c);
            }

        // tendrils
        juce::Path local;
        juce::Path& path = scratch != nullptr ? *scratch : local;
        const int nT = (int) (b.tendrilCount() * q.tendrilFrac());
        const int step = std::max (1, b.tendrilCount() / std::max (1, nT));
        const float lw = juce::jlimit (0.5f, 2.2f, radius / 120.0f);
        // three tone buckets (i % 3), each one stroke for the inner, thicker
        // halves and one for the fine curling tips: six strokes per bloom
        static constexpr float bAlpha[] = { 0.9f, 0.65f, 0.42f }, bWidth[] = { 1.35f, 1.0f, 0.7f }, bHot[] = { 0.6f, 0.3f, 0.0f };
        float xy[Bloom::kPts * 2];
        for (int bk = 0; bk < 3; ++bk)
            for (int pass = 0; pass < 2; ++pass)
            {
                path.clear();
                for (int i = bk * step; i < b.tendrilCount(); i += 3 * step)
                {
                    const int np = b.tendrilPath (i, xy), half = np / 2;
                    const int k0 = pass == 0 ? 0 : half, k1 = pass == 0 ? half : np - 1;
                    path.startNewSubPath (cx + xy[k0 * 2] * radius, cy + xy[k0 * 2 + 1] * radius);
                    for (int k = k0 + 1; k <= k1; ++k) path.lineTo (cx + xy[k * 2] * radius, cy + xy[k * 2 + 1] * radius);
                }
                if (path.isEmpty()) continue;
                const juce::Colour c = pass == 0 ? amber.interpolatedWith (gold, bHot[bk]) : amber;
                g.setColour (c.withAlpha (e * bAlpha[bk] * (pass == 0 ? 0.8f : 0.55f)));
                g.strokePath (path, juce::PathStrokeType (lw * bWidth[bk] * (pass == 0 ? 1.5f : 0.7f), juce::PathStrokeType::beveled));
            }

        // white-hot core
        const float hc = b.heat;
        glow (g, sp.glow, cx, cy, R * 0.55f, gold.withAlpha (juce::jlimit (0.0f, 1.0f, e * 0.55f + hc * 0.3f)));
        glow (g, sp.glow, cx, cy, R * (0.16f + 0.12f * hc), pal.hot.withAlpha (juce::jlimit (0.0f, 1.0f, 0.3f + 0.7f * hc)));
        glow (g, sp.glow, cx, cy, R * 0.07f, juce::Colours::white.withAlpha (juce::jlimit (0.0f, 1.0f, hc)));

        // sparks
        const bool sg = q.sparkGlow();
        for (int i = 0; i < b.sparks.count(); ++i)
        {
            const auto& s = b.sparks[i];
            const float a = ParticlePool<96>::fade (s) * std::min (1.0f, e * 1.5f + 0.2f);
            const float x = cx + s.x * radius, y = cy + s.y * radius, sz = std::max (1.0f, s.size * radius);
            const juce::Colour c = gold.interpolatedWith (pal.hot, s.heat);
            if (sg && sz > 1.5f) glow (g, sp.glow, x, y, sz * 3.0f, c.withAlpha (a * 0.5f));
            g.setColour (c.withAlpha (a));
            g.fillRect (x - sz * 0.5f, y - sz * 0.5f, sz, sz);
        }
    }

    //==========================================================================
    // HUD text: thin monospace, restrained. Each line is either
    //   "LABEL|value"  -> small dim label left, value right-aligned
    //   "# TITLE"      -> wide-spaced title
    //   anything else  -> an equation line in the HUD colour
    // Returns the height used. Lines that do not fit are dropped.
    inline juce::Font hudFont (float height)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height * sk::kTextScale, juce::Font::plain));
    }

    inline float drawHudText (juce::Graphics& g, juce::Rectangle<float> area, const juce::StringArray& lines,
                              const Palette& pal, float height = 11.0f, float alpha = 1.0f)
    {
        if (area.getWidth() < 40.0f || area.getHeight() < height) return 0.0f;
        const float lh = height * 1.45f;
        float y = area.getY();
        for (const auto& s : lines)
        {
            if (y + lh > area.getBottom() + 0.5f) break;
            const juce::Rectangle<float> row (area.getX(), y, area.getWidth(), lh);
            if (s.startsWith ("# "))
            {
                g.setColour (pal.hud.withAlpha (alpha * 0.9f));
                g.setFont (hudFont (height * 1.5f).withExtraKerningFactor (0.35f));
                g.drawText (s.substring (2), row.withHeight (lh * 1.2f), juce::Justification::centredLeft, false);
                y += lh * 1.35f;
                continue;
            }
            const int bar = s.indexOfChar ('|');
            if (bar >= 0)
            {
                g.setFont (hudFont (height * 0.82f).withExtraKerningFactor (0.18f));
                g.setColour (pal.hudDim.withAlpha (alpha * 0.85f));
                g.drawText (s.substring (0, bar), row, juce::Justification::centredLeft, true);
                g.setFont (hudFont (height));
                g.setColour (pal.hud.withAlpha (alpha));
                g.drawText (s.substring (bar + 1), row, juce::Justification::centredRight, true);
            }
            else
            {
                g.setFont (hudFont (height));
                g.setColour (pal.hud.withAlpha (alpha * 0.92f));
                g.drawText (s, row, juce::Justification::centredLeft, true);
            }
            y += lh;
        }
        return y - area.getY();
    }

    // The Lorenz equations and the first head's state, for drawHudText.
    inline juce::StringArray lorenzHud (const Lorenz& lz, const juce::String& title = "LORENZ")
    {
        const auto u = [] (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); };
        juce::StringArray l;
        l.add ("# " + title);
        l.add (u ("x\xcc\x87 = \xcf\x83(y \xe2\x88\x92 x)"));
        l.add (u ("y\xcc\x87 = x(\xcf\x81 \xe2\x88\x92 z) \xe2\x88\x92 y"));
        l.add (u ("z\xcc\x87 = xy \xe2\x88\x92 \xce\xb2z"));
        l.add (u ("\xcf\x83 ") + juce::String (lz.p.sigma, 2) + u ("   \xcf\x81 ") + juce::String (lz.p.rho, 2)
               + u ("   \xce\xb2 ") + juce::String (lz.p.beta, 3));
        const V3 h = lz.head (0), v = lz.velocity (0);
        l.add ("X|" + juce::String (h.x, 3));
        l.add ("Y|" + juce::String (h.y, 3));
        l.add ("Z|" + juce::String (h.z, 3));
        l.add ("V|" + juce::String (std::sqrt (v.x * v.x + v.y * v.y + v.z * v.z), 1));
        return l;
    }

    //==========================================================================
    // Backdrop: Marble + ambient Lorenz + blooms on trigger(), Timer-driven.
    // Paints its whole area (opaque). Does not take mouse clicks unless
    // setBloomOnClick(true).
    //
    //   ink::Backdrop bg;  addAndMakeVisible (bg);  bg.toBack();
    //   bg.setPalette (ink::Palette::forStyle());   bg.trigger (0.5f, 0.5f, 1.0f);
    class Backdrop : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int kMaxBlooms = 5;
        static constexpr int kMarbleMaxW = 128, kMarbleMaxH = 96;

        Backdrop()
        {
            setOpaque (true);
            setInterceptsMouseClicks (false, false);
            lorenz.set (lorenz.p);
            lorenz.reset (seed);
            marble.p.seed = seed;
            sprites.build();
            setFrameRate (30);
        }

        ~Backdrop() override { stopTimer(); }

        //----------------------------------------------------------------------
        void setPalette (const Palette& p) { pal = p; marbleDirty = true; repaint(); }
        const Palette& palette() const { return pal; }

        void setFrameRate (int hz) { fps = juce::jlimit (1, 60, hz); startTimerHz (fps); }
        // Per-frame paint budget in ms; quality steps down when exceeded.
        void setBudgetMs (float ms) { budgetMs = juce::jlimit (0.5f, 50.0f, ms); }
        // Cheap mode: lowest quality, marble refreshed every 4th frame.
        void setCheap (bool c) { cheap = c; q.level = c ? 3 : 0; marbleDirty = true; }
        void setSeed (uint32_t s) { seed = s; marble.p.seed = s; lorenz.reset (s); bloomSeed = s * 7919u; marbleDirty = true; }

        void setMarble (const Marble::Params& m) { marble.set (m); marbleDirty = true; }
        void setMarbleLevel (float opacity) { marbleOpacity = juce::jlimit (0.0f, 1.0f, opacity); }
        void setLorenz (const Lorenz::Params& lp, bool restart = false) { lorenz.set (lp); if (restart) lorenz.reset (seed); }
        void setLorenzLevel (float a) { lorenzLevel = juce::jlimit (0.0f, 1.0f, a); }
        // Where the attractor sits, as a fraction of the bounds (default: all).
        void setLorenzArea (juce::Rectangle<float> rel) { lorenzRel = rel; }
        // HUD: Lorenz equations + readout top-left, plus your own lines.
        void setHud (bool on, const juce::String& title = "LORENZ") { hudOn = on; hudTitle = title; }
        void setHudLines (const juce::StringArray& extra) { hudExtra = extra; }
        void setBloomOnClick (bool b) { bloomOnClick = b; setInterceptsMouseClicks (b, false); }

        // x, y normalised 0..1 in this component; energy 0..1.5.
        void trigger (float x, float y, float energy, float hue = 0.0f)
        {
            int slot = 0;
            float oldest = -1.0f;
            for (int i = 0; i < kMaxBlooms; ++i)
            {
                if (! blooms[i].b.alive()) { slot = i; oldest = 1e9f; break; }
                if (blooms[i].b.age > oldest) { oldest = blooms[i].b.age; slot = i; }
            }
            Bloom::Params bp = bloomParams;
            bp.energy = energy;
            bp.hue = hue;
            bp.radius = bloomParams.radius * (0.6f + 0.4f * juce::jlimit (0.0f, 1.5f, energy));
            bloomSeed = bloomSeed * 1664525u + 1013904223u;
            blooms[slot].b.start (bp, bloomSeed);
            blooms[slot].x = juce::jlimit (0.0f, 1.0f, x);
            blooms[slot].y = juce::jlimit (0.0f, 1.0f, y);
        }
        void setBloomParams (const Bloom::Params& bp) { bloomParams = bp; }

        int qualityLevel() const { return q.level; }
        float lastPaintMs() const { return avgMs; }
        Lorenz& lorenzSim() { return lorenz; }

        //----------------------------------------------------------------------
        void paint (juce::Graphics& g) override
        {
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            const auto r = getLocalBounds().toFloat();
            g.fillAll (pal.bg);
            if (r.getWidth() < 4.0f || r.getHeight() < 4.0f) return;
            const float shortSide = std::min (r.getWidth(), r.getHeight());

            // marble (low-res, upscaled); skipped on tiny windows
            if (marbleOpacity > 0.0f && shortSide >= 24.0f)
            {
                const int cell = q.marbleCell();
                const int w = juce::jlimit (4, kMarbleMaxW, (int) (r.getWidth() / (float) cell));
                const int h = juce::jlimit (3, kMarbleMaxH, (int) (r.getHeight() / (float) cell));
                const int every = cheap ? 4 : 2 + q.level;   // the marble drifts slowly
                if (marbleDirty || ++marbleFrame >= every || marbleImg.getWidth() != w || marbleImg.getHeight() != h)
                {
                    marbleFrame = 0; marbleDirty = false;
                    renderMarbleImage (marbleImg, marbleBuf, w, h, marble, clock, r.getWidth() / r.getHeight(), pal);
                }
                drawMarble (g, marbleImg, r, marbleOpacity);
            }

            if (lorenzLevel > 0.0f && shortSide >= 60.0f)
            {
                const auto la = juce::Rectangle<float> (r.getX() + lorenzRel.getX() * r.getWidth(), r.getY() + lorenzRel.getY() * r.getHeight(),
                                                        lorenzRel.getWidth() * r.getWidth(), lorenzRel.getHeight() * r.getHeight());
                drawLorenz (g, lorenz, la, pal, sprites, q, lorenzLevel, &scratch);
            }

            for (auto& s : blooms)
                if (s.b.alive())
                    drawBloom (g, s.b, { r.getX() + s.x * r.getWidth(), r.getY() + s.y * r.getHeight() },
                               s.b.p.radius * shortSide, pal, sprites, q, &scratch);

            if (hudOn && r.getWidth() >= 220.0f && r.getHeight() >= 120.0f)
            {
                const float fh = juce::jlimit (8.0f, 12.0f, shortSide / 40.0f);
                auto lines = lorenzHud (lorenz, hudTitle);
                lines.addArray (hudExtra);
                drawHudText (g, { r.getX() + 16.0f, r.getY() + 14.0f, std::min (190.0f, r.getWidth() * 0.4f), r.getHeight() - 28.0f },
                             lines, pal, fh, 0.85f);
            }

            adapt ((float) (juce::Time::getMillisecondCounterHiRes() - t0));
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (bloomOnClick && getWidth() > 0 && getHeight() > 0)
                trigger (e.position.x / (float) getWidth(), e.position.y / (float) getHeight(), 1.0f);
        }

    private:
        struct Slot { Bloom b; float x = 0.5f, y = 0.5f; };

        Palette pal = Palette::forStyle();
        Sprites sprites;
        Marble marble;
        Lorenz lorenz;
        Slot blooms[kMaxBlooms];
        Bloom::Params bloomParams;
        Quality q;
        juce::Image marbleImg;
        float marbleBuf[kMarbleMaxW * kMarbleMaxH] {};
        juce::Path scratch;
        juce::StringArray hudExtra;
        juce::String hudTitle { "LORENZ" };
        juce::Rectangle<float> lorenzRel { 0.0f, 0.0f, 1.0f, 1.0f };
        uint32_t seed = 1, bloomSeed = 7919u;
        int fps = 30, marbleFrame = 0, overCount = 0, underCount = 0;
        float budgetMs = 6.0f, avgMs = 0.0f, marbleOpacity = 1.0f, lorenzLevel = 0.8f, clock = 0.0f;
        double lastTick = 0.0;
        bool cheap = false, hudOn = false, bloomOnClick = false, marbleDirty = true;

        void timerCallback() override
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            const float dt = lastTick > 0.0 ? (float) juce::jlimit (0.0, 0.1, (now - lastTick) * 0.001) : 1.0f / (float) fps;
            lastTick = now;
            if (! isShowing()) return;      // hidden: hold still, cost nothing
            clock += dt;
            lorenz.step (dt);
            for (auto& s : blooms) s.b.step (dt);
            repaint();
        }

        // Smoothed paint time; step quality down fast, back up slowly.
        void adapt (float ms)
        {
            avgMs = avgMs * 0.85f + ms * 0.15f;
            if (cheap) { q.level = 3; return; }
            if (avgMs > budgetMs) { underCount = 0; if (++overCount >= 6 && q.level < 3) { ++q.level; overCount = 0; marbleDirty = true; } }
            else if (avgMs < budgetMs * 0.45f) { overCount = 0; if (++underCount >= 90 && q.level > 0) { --q.level; underCount = 0; marbleDirty = true; } }
            else { overCount = 0; underCount = 0; }
        }

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Backdrop)
    };
}

#endif // SK_INK_CORE_ONLY
