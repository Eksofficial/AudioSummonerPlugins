#pragma once
// Conclave: Flight. A drawn path round the listener that the chosen layers travel (docs/CONCLAVE.md, "Flight").
//
// Doppler: a layer's sound runs through a delay line. What is heard at time t left the source at the path time u with  t = u + (distance(u) - nearest) / c,
// so the pitch ratio is c / (c + radial speed), the true one, and the angle and level are those of the same moment u. The nearest moment has no delay:
// it is heard when it is drawn. A delay line rather than a pitch ratio in the voices: it works for every engine and for noise and recordings alike,
// and the delay is continuous by construction, so nothing clicks. A restart (a new note, a loop's next turn) fades from the old position to the new in 10 ms.
//
// Message thread: FlightRecorder, flightHit, setFlightHit, varyFlight, planFlight. Audio thread: FlightRun, no allocation, no lock.
#include "ConclaveState.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace cnc
{
    constexpr double kSoundSpeed = 343.0, kFlightFar = 150.0;   // m/s; nothing is farther than this, m
    constexpr float kFlightPi = 3.14159265f;

    struct FlightXY { float x = 0, y = 2; };

    // the path at time t (0..1): cubic between the points, with one speed at each point, so no corners in speed
    inline FlightXY flightPath (const FlightPt* p, int n, float t)
    {
        if (n <= 0) return {};
        if (n == 1 || t <= p[0].t) return { p[0].x, p[0].y };
        if (t >= p[n - 1].t) return { p[n - 1].x, p[n - 1].y };
        int i = 0, hi = n - 1; while (hi - i > 1) { const int m = (i + hi) / 2; if (p[m].t <= t) i = m; else hi = m; }
        auto step = [p] (int k) { return std::max (1.0e-5f, p[k + 1].t - p[k].t); };
        auto slope = [&] (int k, float FlightPt::* v)
        {
            if (k <= 0) return (p[1].*v - p[0].*v) / step (0);
            if (k >= n - 1) return (p[n - 1].*v - p[n - 2].*v) / step (n - 2);
            const float a = step (k - 1), b = step (k); return ((p[k].*v - p[k - 1].*v) / a * b + (p[k + 1].*v - p[k].*v) / b * a) / (a + b);
        };
        const float h = step (i), s = std::min (1.0f, std::max (0.0f, (t - p[i].t) / h)), s2 = s * s, s3 = s2 * s;
        auto at = [&] (float FlightPt::* v) { return (2 * s3 - 3 * s2 + 1) * (p[i].*v) + (s3 - 2 * s2 + s) * h * slope (i, v) + (-2 * s3 + 3 * s2) * (p[i + 1].*v) + (s3 - s2) * h * slope (i + 1, v); };
        return { at (&FlightPt::x), at (&FlightPt::y) };
    }

    inline double flightSeconds (const Flight& f) { return std::max (0.05, (double) f.seconds / std::max (0.1f, f.speed)); }   // one pass of the path
    inline double flightRunSeconds (const Flight& f)                                                                        // with the layers that start late
    {
        float late = 0; for (int l = 0; l < kLayers; ++l) if ((f.layers >> l) & 1) late = std::max (late, f.layer[(size_t) l].time);
        return flightSeconds (f) + late;
    }
    // where layer l is (l < 0: the main path) at u seconds of the flight; wild = null: without the irregular movement
    struct FlightWild { float f[6] {}, ph[6] {}; };
    inline FlightWild flightWild (std::uint32_t seed)
    {
        FlightWild w; static const float hz[3] = { 0.6f, 1.3f, 2.7f };
        for (int i = 0; i < 6; ++i) { auto r = [&] (std::uint32_t k) { std::uint32_t x = (seed + 0x9e3779b9u * (std::uint32_t) (2 * i) + k) * 2654435761u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return (float) (x >> 8) / 16777216.0f; }; w.f[i] = hz[i % 3] * (0.8f + 0.4f * r (1)); w.ph[i] = r (2); }
        return w;
    }
    inline FlightXY flightAt (const Flight& f, int l, double u, const FlightWild* wild)
    {
        const double dur = flightSeconds (f); const FlightLayer* y = l >= 0 ? &f.layer[(size_t) l] : nullptr;
        float t = (float) std::min (1.0, std::max (0.0, (u - (y ? y->time : 0)) / dur)); if (f.reverse) t = 1 - t;
        FlightXY q = y != nullptr && y->n > 0 ? flightPath (y->p.data(), std::min (y->n, (int) kFlightOwn), t) : flightPath (f.p.data(), std::min (f.n, (int) kFlightPts), t);
        if (y != nullptr && (y->angle != 0 || y->distance != 0))
        {
            const float a = y->angle * kFlightPi / 180, c = std::cos (a), s = std::sin (a); q = { q.x * c + q.y * s, q.y * c - q.x * s };
            const float k = y->distance / std::sqrt (q.x * q.x + q.y * q.y + 1); q.x += q.x * k; q.y += q.y * k;
        }
        q.x *= f.distance; q.y *= f.distance;
        if (wild != nullptr && f.wild > 0)
        {
            static const float amp[3] = { 1, 0.5f, 0.25f }; const double v = std::max (0.0, u);
            for (int i = 0; i < 6; ++i) { const float m = f.wild * amp[i % 3] * (float) std::sin (6.283185307 * (wild->f[i] * v + wild->ph[i])); (i < 3 ? q.x : q.y) += m; }
        }
        return q;
    }
    inline double flightFar (FlightXY q) { return std::min (kFlightFar, std::sqrt ((double) q.x * q.x + (double) q.y * q.y)); }

    // the nearest moment of layer l, in seconds of the flight (the first one if several are as near)
    inline double flightNearest (const Flight& f, int l)
    {
        const double off = l >= 0 ? f.layer[(size_t) l].time : 0, a = std::max (0.0, off), b = std::max (a, off + flightSeconds (f));
        constexpr int N = 4000; double best = 1e30, at = a; for (int i = 0; i <= N; ++i) { const double u = a + (b - a) * i / N, d = flightFar (flightAt (f, l, u, nullptr)); if (d < best - 1e-6) { best = d; at = u; } }
        double lo = std::max (a, at - (b - a) / N), hi = std::min (b, at + (b - a) / N);
        for (int i = 0; i < 50; ++i) { const double m1 = lo + (hi - lo) / 3, m2 = hi - (hi - lo) / 3; if (flightFar (flightAt (f, l, m1, nullptr)) < flightFar (flightAt (f, l, m2, nullptr))) hi = m2; else lo = m1; }
        const double u = 0.5 * (lo + hi); return flightFar (flightAt (f, l, u, nullptr)) <= best ? u : at;
    }
    inline float flightHit (const Flight& f) { return f.n > 0 ? (float) (flightNearest (f, -1) / flightSeconds (f)) : 0.0f; }   // the main path's nearest moment, 0..1 of the flight

    // Drags the hit to `to` (0..1 of the flight): the time before it is stretched or squeezed, and the time after. False when the nearest moment is an end.
    inline bool setFlightHit (Flight& f, float to)
    {
        if (f.n < 2) return false;
        to = std::min (0.98f, std::max (0.02f, to)); const float want = f.reverse ? 1 - to : to;       // as drawn
        for (int round = 0; round < 6; ++round)
        {
            float now = flightHit (f); if (f.reverse) now = 1 - now;
            if (now < 0.005f || now > 0.995f) return round > 0;
            if (std::fabs (now - want) < 2.0e-5f) break;
            if (round == 0 && f.n < kFlightPts)                     // a point at the hit, so that the shape stays
            {
                int i = 0; while (i < f.n && f.p[(size_t) i].t < now) ++i;
                const bool close = (i < f.n && f.p[(size_t) i].t - now < 0.01f) || (i > 0 && now - f.p[(size_t) i - 1].t < 0.01f);
                if (! close) { const FlightXY q = flightPath (f.p.data(), f.n, now); for (int k = f.n; k > i; --k) f.p[(size_t) k] = f.p[(size_t) k - 1]; f.p[(size_t) i] = { q.x, q.y, now }; ++f.n; }
            }
            auto move = [now, want] (float t) { return t <= now ? t * want / now : want + (t - now) * (1 - want) / (1 - now); };
            for (int i = 0; i < f.n; ++i) f.p[(size_t) i].t = move (f.p[(size_t) i].t);
            for (auto& y : f.layer) for (int i = 0; i < y.n; ++i) y.p[(size_t) i].t = move (y.p[(size_t) i].t);
        }
        return true;
    }

    // Relatives of a path. amount 0..1; the same seed and amount give the same; 0 changes nothing.
    inline void varyFlight (Flight& f, std::uint32_t seed, float amount)
    {
        const float a = std::min (1.0f, std::max (0.0f, amount)); if (a <= 0 || f.n <= 0) return;
        auto r = [seed] (std::uint32_t k) { std::uint32_t x = (seed * 2654435761u) ^ (k * 2246822519u + 0x51u); x ^= x >> 15; x *= 2654435761u; x ^= x >> 13; return (float) (x >> 8) / 8388608.0f - 1; };
        float far = 1; for (int i = 0; i < f.n; ++i) far = std::max (far, std::sqrt (f.p[(size_t) i].x * f.p[(size_t) i].x + f.p[(size_t) i].y * f.p[(size_t) i].y));
        const float turn = 0.45f * a * r (1), c = std::cos (turn), s = std::sin (turn), grow = std::pow (2.0f, 0.4f * a * r (2)), warp = 0.08f * a * r (3);
        auto bend = [&] (FlightPt* p, int n)
        {
            for (int i = 0; i < n; ++i)
            {
                auto& q = p[i]; const float t = q.t, dx = 0.15f * a * far * std::sin (6.2831853f * ((1 + 0.5f * r (4)) * t + r (5))), dy = 0.15f * a * far * std::sin (6.2831853f * ((1 + 0.5f * r (6)) * t + r (7)));
                const float x = (q.x + dx) * grow, y = (q.y + dy) * grow; q.x = x * c + y * s; q.y = y * c - x * s; q.t = std::min (1.0f, std::max (0.0f, t + warp * std::sin (kFlightPi * t)));
            }
        };
        bend (f.p.data(), f.n); for (auto& y : f.layer) bend (y.p.data(), y.n);
        f.seconds = std::min (60.0f, std::max (0.05f, f.seconds * std::pow (2.0f, 0.35f * a * r (8))));
    }

    // A mouse stroke into a path. Window thread: begin(), add (x, y in metres, the time in milliseconds) for every move, finish (flight).
    class FlightRecorder
    {
    public:
        void begin() { raw.clear(); raw.reserve (4096); }
        void add (float x, float y, double ms)
        {
            if (! std::isfinite (x) || ! std::isfinite (y) || ! std::isfinite (ms)) return;
            if (! raw.empty() && ms <= raw.back().ms) { raw.back().x = x; raw.back().y = y; return; }
            if (raw.size() >= 20000) return;
            raw.push_back ({ x, y, ms });
        }
        // sets the points and the length; false (and nothing changed) when there was no stroke
        bool finish (Flight& f) const
        {
            if (raw.size() < 2) return false;
            const double dur = (raw.back().ms - raw.front().ms) * 0.001; if (! (dur > 0.02)) return false;
            const int N = std::min (2000, std::max (64, (int) (dur * 200))); std::vector<float> x ((size_t) N), y ((size_t) N), sx ((size_t) N), sy ((size_t) N); size_t k = 0;
            for (int i = 0; i < N; ++i)
            {
                const double ms = raw.front().ms + dur * 1000 * i / (N - 1); while (k + 2 < raw.size() && raw[k + 1].ms < ms) ++k;
                const double w = std::min (1.0, std::max (0.0, (ms - raw[k].ms) / (raw[k + 1].ms - raw[k].ms)));
                x[(size_t) i] = (float) (raw[k].x + (raw[k + 1].x - raw[k].x) * w); y[(size_t) i] = (float) (raw[k].y + (raw[k + 1].y - raw[k].y) * w);
            }
            // noise out: a bell of 25 ms; past an end the stroke is mirrored through it, so the ends stay
            const double sigma = 0.025 * (N - 1) / dur; const int wide = std::min (N - 1, (int) (3 * sigma));
            auto get = [N] (const std::vector<float>& v, int i) { if (i < 0) return 2 * v[0] - v[(size_t) (-i)]; if (i >= N) return 2 * v[(size_t) (N - 1)] - v[(size_t) (2 * (N - 1) - i)]; return v[(size_t) i]; };
            for (int i = 0; i < N; ++i)
            {
                double ax = 0, ay = 0, sum = 0; for (int j = -wide; j <= wide; ++j) { const double g = std::exp (-0.5 * j * j / std::max (1.0e-9, sigma * sigma)); ax += g * get (x, i + j); ay += g * get (y, i + j); sum += g; }
                sx[(size_t) i] = (float) (ax / sum); sy[(size_t) i] = (float) (ay / sum);
            }
            float x0 = sx[0], x1 = sx[0], y0 = sy[0], y1 = sy[0]; for (int i = 0; i < N; ++i) { x0 = std::min (x0, sx[(size_t) i]); x1 = std::max (x1, sx[(size_t) i]); y0 = std::min (y0, sy[(size_t) i]); y1 = std::max (y1, sy[(size_t) i]); }
            const float tol = std::max (0.02f, 0.004f * std::max (x1 - x0, y1 - y0));
            // the ends, then each time the sample farthest (at its own time) from the path through the points so far
            std::vector<int> use { 0, N - 1 }; std::array<FlightPt, kFlightPts> p {};
            auto build = [&] { for (size_t i = 0; i < use.size(); ++i) p[i] = { sx[(size_t) use[i]], sy[(size_t) use[i]], (float) use[i] / (float) (N - 1) }; };
            build();
            while ((int) use.size() < kFlightPts)
            {
                float worst = tol; int at = -1; for (int i = 0; i < N; ++i) { const FlightXY q = flightPath (p.data(), (int) use.size(), (float) i / (float) (N - 1)); const float d = std::hypot (q.x - sx[(size_t) i], q.y - sy[(size_t) i]); if (d > worst) { worst = d; at = i; } }
                if (at < 0) break;
                const auto where = std::lower_bound (use.begin(), use.end(), at); if (where != use.end() && *where == at) break;
                use.insert (where, at); build();
            }
            f.n = (int) use.size(); f.p = {}; for (int i = 0; i < f.n; ++i) f.p[(size_t) i] = p[(size_t) i];
            f.seconds = (float) std::min (60.0, std::max (0.05, dur)); return true;
        }
    private:
        struct Raw { float x, y; double ms; }; std::vector<Raw> raw;
    };

    // what the audio thread needs to have been searched for: worked out in setState
    struct FlightPlan { std::array<double, kLayers> near {}, hit {}; double main = 0, inNear = 0; };   // the distance that has no delay, m; the nearest moment, s
    inline FlightPlan planFlight (const Flight& f)
    {
        FlightPlan p; if (! f.on || f.n <= 0) return p;
        p.main = flightNearest (f, -1); p.inNear = std::max (0.0, flightFar (flightAt (f, -1, p.main, nullptr)) - 2.5 * f.wild);
        for (int l = 0; l < kLayers; ++l)
        {
            p.hit[(size_t) l] = flightNearest (f, l);
            p.near[(size_t) l] = std::max (0.0, flightFar (flightAt (f, l, p.hit[(size_t) l], nullptr)) - 2.5 * f.wild);      // the irregular movement may bring it nearer than the path
        }
        return p;
    }

    class FlightRun
    {
    public:
        enum { kIn = kLayers, kSlots };              // a slot more for Conclave FX's input, which flies the main path
        struct Pos { float x = 0, y = 2, speed = 0; };

        void prepare (double rate)
        {
            sr = rate; size_t n = 1024; while ((double) n < sr * (kFlightFar / kSoundSpeed) + 4 * kBlock) n *= 2;
            mask = (long long) n - 1; line.assign (n * kSlots * 4, 0.0f); fade = std::max (kBlock, (int) (0.01 * sr)); reset();
        }
        void reset() { now = 0; cur = old = -1; f = nullptr; for (auto& t : tap) for (auto& q : t) q = Tap {}; from.fill (-1); last.fill (-1); for (auto& v : src) v = 0; pos = {}; }
        bool active() const { return f != nullptr; }
        const Flight* flight() const { return f; }

        // first in every block; flight = null when it is off
        void begin (const Flight* flight, const FlightPlan& pl, std::uint32_t seed)
        {
            if (flight == nullptr) { if (f != nullptr) { f = nullptr; cur = old = -1; for (auto& t : tap) for (auto& q : t) q = Tap {}; for (auto& v : src) v = 0; } return; }
            f = flight; plan = pl; wild = flightWild (seed); dur = std::llround (flightRunSeconds (*f) * sr);
            if (f->loop && cur >= 0 && now + kBlock - 1 - cur >= dur) start ((int) std::max<long long> (0, cur + dur - now));
            sources();
        }
        // a note starts it, at this sample of the block
        void start (int at)
        {
            if (f == nullptr) return;
            const long long t = now + at; if (cur >= 0 && t - cur < fade) return;                  // a chord is one start
            old = cur; cur = t; for (auto& y : tap) { y[1] = y[0]; y[0] = Tap {}; }
            sources();
        }
        // the sample (0..31) of a voice's stretch that begins at `at` in this block at which layer l is struck, or -1
        int strikeAt (int l, int at) const
        {
            if (f == nullptr || cur < 0 || ! ((f->hitLayers >> l) & 1) || f->hit <= 0) return -1;
            const long long a = now + at, h = std::llround (plan.hit[(size_t) l] * sr);
            auto in = [a] (long long x) { return x >= a && x < a + kBlock ? (int) (x - a) : -1; };
            int k = in (cur + h);
            if (k < 0 && old >= 0 && old + h < cur) k = in (old + h);
            if (k < 0 && f->loop) k = in (cur + dur + h);
            return k;
        }
        float progress() const { return f == nullptr || cur < 0 ? -1.0f : (float) std::min (1.0, (double) (now - cur) / (double) std::max (1LL, dur)); }
        const float* modSources() const { return src; }                                             // angle -1..1, distance, speed, closeness 0..1
        Pos mainPos() const { return pos; }

        // one following layer's 32 samples (four channels; a null input is silence) through the delay line; where it is at their end
        void process (int l, const float* const in[4], float (&out)[4][kBlock], Pos& where)
        {
            const size_t n = (size_t) (mask + 1); float* buf = line.data() + n * 4 * (size_t) l;
            if (last[(size_t) l] != now - kBlock) from[(size_t) l] = now;
            last[(size_t) l] = now;
            for (int c = 0; c < 4; ++c) for (int i = 0; i < kBlock; ++i) buf[n * (size_t) c + (size_t) ((now + i) & mask)] = in[c] != nullptr ? in[c][i] : 0.0f;
            const bool two = old >= 0 && cur >= 0 && now - cur < fade;
            float d0[2], d1[2];
            for (int k = 0; k < (two ? 2 : 1); ++k)
            {
                Tap& q = tap[(size_t) l][k]; const long long st = k == 0 ? cur : old;
                if (! q.live) { const double t = st < 0 ? 0.0 : std::max (0.0, (double) (now - st) / sr); q.u = t; q.D = solve (l, t, q.u); q.live = true; }
                const double t1 = st < 0 ? 0.0 : std::max (0.0, (double) (now + kBlock - st) / sr); q.u += st < 0 ? 0.0 : kBlock / sr;
                double D = solve (l, t1, q.u); D = std::min (q.D + 0.4 * kBlock, std::max (q.D - 0.4 * kBlock, D));      // never more than the ratio 0.6 .. 1.4
                d0[k] = (float) q.D; d1[k] = (float) D; q.D = D;
            }
            for (int i = 0; i < kBlock; ++i)
            {
                const float w = two ? std::min (1.0f, std::max (0.0f, (float) (now + i - cur) / (float) fade)) : 1.0f;
                for (int c = 0; c < 4; ++c) out[c][i] = 0;
                for (int k = 0; k < (two ? 2 : 1); ++k)
                {
                    const float g = k == 0 ? w : 1 - w; if (g <= 0) continue;
                    const double back = 2 + d0[k] + (double) (d1[k] - d0[k]) * (i + 1) / kBlock; const long long whole = (long long) back; const float part = (float) (back - (double) whole);
                    const long long at = now + i - whole; const float x = 1 - part; const long long b = part > 0 ? at - 1 : at; const float t = part > 0 ? x : 0.0f;
                    if (b + 2 < from[(size_t) l]) continue;
                    for (int c = 0; c < 4; ++c)
                    {
                        const float* q = buf + n * (size_t) c; auto s = [&] (long long j) { return j < from[(size_t) l] || j < 0 ? 0.0f : q[(size_t) (j & mask)]; };
                        const float ym = s (b - 1), y0 = s (b), y1 = s (b + 1), y2 = s (b + 2);
                        const float c1 = 0.5f * (y1 - ym), c2 = ym - 2.5f * y0 + 2 * y1 - 0.5f * y2, c3 = 0.5f * (y2 - ym) + 1.5f * (y0 - y1);
                        out[c][i] += g * (((c3 * t + c2) * t + c1) * t + y0);
                    }
                }
            }
            where = look (l, tap[(size_t) l][0].u);
        }
        void endBlock() { now += kBlock; }

    private:
        struct Tap { double u = 0, D = 0; bool live = false; };     // u: the path time now heard; D: its delay in samples
        double delayOf (int l, double u) const { return std::max (0.0, flightFar (flightAt (*f, path (l), u, &wild)) - (l == kIn ? plan.inNear : plan.near[(size_t) l])) / kSoundSpeed; }
        static int path (int l) { return l == kIn ? -1 : l; }
        double solve (int l, double t, double& u) const            // t = u + delay (u); returns the delay in samples
        {
            double v = u; for (int i = 0; i < 6; ++i) { const double next = t - delayOf (l, v); const bool near = std::fabs (next - v) < 2.0e-7; v = next; if (near) break; }
            u = v; return std::max (0.0, t - v) * sr;
        }
        Pos look (int l, double u) const
        {
            l = path (l); const FlightXY a = flightAt (*f, l, u - 0.001, &wild), b = flightAt (*f, l, u + 0.001, &wild), q = flightAt (*f, l, u, &wild);
            const double t = u - (l >= 0 ? f->layer[(size_t) l].time : 0); const bool moving = cur >= 0 && t > 0 && t < flightSeconds (*f);
            return { q.x, q.y, moving ? (float) (std::hypot (b.x - a.x, b.y - a.y) / 0.002) : 0.0f };
        }
        void sources()                                              // from the main path, at the moment that is heard at this block
        {
            const double t = cur < 0 ? 0.0 : std::max (0.0, (double) (now - cur) / sr);
            pos = look (-1, t); const float d = (float) flightFar ({ pos.x, pos.y });
            src[0] = std::atan2 (pos.x, pos.y) / kFlightPi; src[1] = std::min (1.0f, d / 50); src[2] = std::min (1.0f, pos.speed / 60); src[3] = 1 / (1 + d / 3);
        }
        double sr = 48000; long long now = 0, cur = -1, old = -1, dur = 1, mask = 0; int fade = 480; const Flight* f = nullptr; FlightPlan plan; FlightWild wild; Pos pos; float src[4] {};
        std::array<std::array<Tap, 2>, kSlots> tap {}; std::array<long long, kSlots> from {}, last {}; std::vector<float> line;
    };
}
