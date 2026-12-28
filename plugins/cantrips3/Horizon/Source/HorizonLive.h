#pragma once

// Horizon's live fall (plain C++, 1.7.0): the track itself falls into the hole, in every speaker, and comes back.
//
// The fall is the one in HorizonDsp.h (the same clock, readers, filter, disc, bending echoes, erosion and level hold), read from a memory
// of the track that goes on being written while it falls. The clock only ever slows, so the reader is always behind the track: it never
// needs a sound that has not arrived, and nothing is delayed. A fall starts as the track itself and is handed over in 80 ms.
//   Memory  what falls: the track, or, once that has gone quiet, a repeat of what fell (Repeat While Falling)
//   Fall    one fall of every speaker and its last echo
//   Live    the trigger, the clock (seconds, or the host's beats), the ways back, and up to three falls sounding at once
// Nothing allocates while audio runs: prepare() and allocate() make the room.

#include "SkDsp.h"
#include "HorizonSettings.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace hzn
{
    enum { kLiveCh = 8, kLfe = 3 };                      // L R C LFE Ls Rs Lsr Rsr

    inline double eased (double v) { v = std::max (0.0, std::min (1.0, v)); return v * v * (3.0 - 2.0 * v); }   // a fade without corners

    // the speakers a track has (a mono track feeds both sides, so it counts as two)
    struct Speakers
    {
        int slots = 2;                                   // the highest one, plus one
        bool has[kLiveCh] = { true, true, false, false, false, false, false, false };
        int list[kLiveCh] = { 0, 1 }, count = 2;
        bool surround = false;
        void set (int mask)
        {
            if ((mask & ~3) == 0 || (mask & 3) != 3) mask = 3;
            count = 0; slots = 2;
            for (int c = 0; c < kLiveCh; ++c) { has[c] = (mask >> c & 1) != 0; if (has[c]) { list[count++] = c; slots = c + 1; } }
            surround = count > 2;
        }
    };

    //==========================================================================
    class Memory
    {
    public:
        long long now = -1;                              // the newest sample; the ones before it go back `size`
        void prepare (int samples) { size = samples; now = -1; for (auto& c : ch) { c.clear(); c.shrink_to_fit(); } }
        void allocate (const Speakers& s) { for (int k = 0; k < s.count; ++k) if (ch[s.list[k]].empty()) ch[s.list[k]].assign ((size_t) size, 0.0f); }
        bool room (const Speakers& s) const { for (int k = 0; k < s.count; ++k) if (ch[s.list[k]].empty()) return false; return true; }
        void forget() { now = -1; }                      // (what was there is never read again, so nothing has to be wiped)
        void next() { ++now; }
        void write (int c, double v) { ch[c][(size_t) (now % size)] = (float) v; }
        inline float at (int c, long long i) const
        {
            if (i > now) i = now;
            return i < 0 || i <= now - size ? 0.0f : ch[c][(size_t) (i % size)];
        }
        inline double read (int c, double p) const
        {
            const long long i = (long long) std::floor (p); const double f = p - (double) i;
            const double y1 = at (c, i);
            if (f == 0.0) return y1;
            const double y0 = at (c, i - 1), y2 = at (c, i + 1), y3 = at (c, i + 2);
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }
    private:
        int size = 1;
        std::vector<float> ch[kLiveCh];
    };

    //==========================================================================
    class Fall
    {
    public:
        void prepare (double rate)
        {
            sr = rate; maxDelay = (int) (1.6 * sr) + 8;
            for (auto& l : line) { l.clear(); l.shrink_to_fit(); }
            dcR = std::exp (-sk::twoPi * 38.3 / sr); lensK = 1.0 - std::pow (0.65, 48000.0 / sr);
            holdK = sr / 48000.0; holeK = 48000.0 / sr; knobK = 1.0 - std::exp (-(double) kStep / (0.02 * sr));
            on = false;
        }
        void allocate (const Speakers& s) { for (int k = 0; k < s.count; ++k) if (line[s.list[k]].empty()) line[s.list[k]].assign ((size_t) maxDelay, 0.0f); }

        bool on = false;
        bool falling() const { return on && ! past; }
        double u() const { return uNow; }
        double rateNow() const { return past ? 0.0 : rate; }
        double eroded() const { return erodeNow; }
        double angle() const { return theta; }
        double lag() const { return (double) (mem->now - T0) - P; }   // samples behind the track
        void trackIsBack() { under = true; }
        long long age() const { return t; }
        long long since() const { return past ? tPast : 0; }        // samples since the horizon

        // m: what falls, from its newest sample on. loud: how loud the track is. open: how much of the track was heard just now.
        // under: the track is back over the last echo, so the tidal note stops at the horizon
        void begin (const Memory& m, const Speakers& s, const Settings& set, unsigned seed, double loud, double open, bool trackReturns)
        {
            mem = &m; sp = s; st = want = set; T0 = m.now; from = open; under = trackReturns; src = std::max (loud, 1.0e-4);
            t = tPast = 0; P = 0.0; past = false; on = true; uNow = 0.0; uEnd = 1.0; rate = 1.0; tick = 0; quickAt = -1;
            rng.seed (seed * 2654435761u + 31u);
            theta = subPh = erodeNow = 0.0; discIn = 0; wp = 0; filled = 0; envP = loud * loud; agc = 1.0;
            for (int c = 0; c < kLiveCh; ++c) { ic1[c] = ic2[c] = dcX[c] = dcY[c] = fbS[c] = held[c] = 0.0; holdN[c] = hole[c] = 0; }
            for (auto& g : dust) g.on = false;
            for (auto& g : grains) g.on = false;
            // the stretcher's grains are already running, so that together they are the track itself at the first sample
            const int G = (int) (0.09 * sr) & ~1;
            grains[0] = { true, (double) T0 - G / 2, G / 2, G }; grains[1] = { true, (double) T0, 0, G }; spawnIn = G / 2;
            placeSpeakers();
            setFilter (0.0);
        }
        // the horizon, or let go before it: the last echo from here on
        void land (bool atHorizon = false) { if (falling()) { uEnd = atHorizon ? 1.0 : std::min (1.0, uNow); past = true; tPast = 0; } }
        void fade (double seconds) { if (on && quickAt < 0) { quickAt = t; quickN = std::max (1.0, seconds * sr); } }
        void stop() { on = false; }
        void loudness (double r) { src = std::max (r, 1.0e-4); }
        void follow (const Settings& s) { want = s; }

        // Adds one sample of the fall to y. x: the track now; along: how far the fall is (0 to 1).
        void next (const double* x, double* y, double along)
        {
            if (! on) return;
            const int afterS = std::max (1, (int) (st.after * sr)), tail = (int) (0.4 * sr);
            if ((past && tPast >= afterS + tail) || (quickAt >= 0 && (double) (t - quickAt) >= quickN)) { on = false; return; }
            const double u = past ? uEnd : along;
            uNow = u;
            if ((tick++ % kStep) == 0)
            {
                followKnobs();
                if (! past) rate = std::pow (std::max (0.0, 1.0 - u), st.pull - 1.0);
                setFilter (u); curve = std::pow (u, 1.5);
            }
            const int lensTail = (int) (0.02 * sr);
            const bool reading = ! past || tPast < lensTail;
            const double leave = past ? eased (1.0 - (double) tPast / lensTail) : 1.0;
            const double pos = (double) T0 + P;                      // (read, then move: the first sample is the track's own)
            double s[kLiveCh] = {}, o[kLiveCh] = {}, d[kLiveCh] = {};

            // ---- the two readers ----
            if (reading)
            {
                if (--spawnIn <= 0)
                {
                    const double lr = 1.0 - rate; const int G = (int) ((0.09 + 0.16 * lr * lr) * sr);
                    for (auto& g : grains) if (! g.on) { g = { true, pos + (rate < 0.6 ? (rng.uni() - 0.5) * 0.5 * G : 0.0), 0, G }; break; }
                    spawnIn = std::max (1, G / 2);
                }
                double w[4]; for (size_t k = 0; k < grains.size(); ++k) w[k] = grains[k].on ? 0.5 - 0.5 * std::cos (sk::twoPi * grains[k].age / grains[k].len) : 0.0;
                // (it starts as the tape alone: side by side at nearly the same speed, the two readers cancel)
                const double red = 1.0 + (st.redshift - 1.0) * std::min (1.0, u / 0.25);
                for (int k = 0; k < sp.count; ++k)
                {
                    const int c = sp.list[k]; const double tape = mem->read (c, pos);
                    if (c == kLfe) { s[c] = tape * leave; continue; }
                    double grain = 0.0;
                    if (red < 1.0) for (size_t q = 0; q < grains.size(); ++q) if (grains[q].on) grain += mem->read (c, grains[q].p + grains[q].age) * w[q];
                    s[c] = (red * tape + (1.0 - red) * grain) * leave;
                }
                for (auto& g : grains) if (g.on && ++g.age >= g.len) g.on = false;
                P += rate;
            }
            for (int k = 0; k < sp.count; ++k)
            {   // the highs close; no DC from the slowed reader
                const int c = sp.list[k];
                const double v3 = s[c] - ic2[c], v1 = a1 * ic1[c] + a2 * v3, v2 = ic2[c] + a2 * ic1[c] + a3 * v3;
                ic1[c] = 2.0 * v1 - ic1[c]; ic2[c] = 2.0 * v2 - ic2[c];
                s[c] = v2;
                if (c != kLfe) { s[c] = v2 - dcX[c] + dcR * dcY[c]; dcX[c] = v2; dcY[c] = s[c]; }
            }

            // ---- the disc, round every speaker of the room ----
            theta += sk::twoPi * (0.12 + (st.orbitHz - 0.12) * u * u) / sr; if (theta > sk::twoPi) theta -= sk::twoPi;
            if (! past && st.disc > 0.0 && --discIn <= 0)
            {
                for (auto& g : dust) if (! g.on)
                {
                    g.on = true; g.age = 0; g.len = (int) ((0.06 + 0.07 * rng.uni()) * sr); g.inc = 1.0 + 0.12 * std::cos (theta) * (0.4 + 0.6 * u);
                    const double late = (double) mem->now - pos - 4.0 - std::max (0.0, g.inc - 1.0) * g.len;     // never ahead of the track
                    g.p = pos + std::min ((rng.uni() - 0.5) * 0.3 * sr, late);
                    g.gain = st.disc * (0.25 + 0.75 * u) * 0.5; place (g, theta + (rng.uni() - 0.5) * 0.6);
                    break;
                }
                discIn = (int) (sr / (12.0 + 30.0 * u) * (0.6 + 0.8 * rng.uni()));
            }
            for (auto& g : dust) if (g.on)
            {
                const double p = g.p + g.age * g.inc;
                double v = 0.5 * (mem->read (0, p) + mem->read (1, p)); if (sp.has[2]) v += 0.7 * mem->read (2, p);
                v *= (0.5 - 0.5 * std::cos (sk::twoPi * g.age / g.len)) * g.gain;
                d[g.a] += v * g.ga; d[g.b] += v * g.gb;
                if (++g.age >= g.len) g.on = false;
            }

            // ---- the bending echoes, a pair of speakers at a time; they ring on after the horizon, fed by nothing ----
            {
                const double la = st.lens, d0 = (0.07 + 0.75 * la * curve) * sr, fb = std::min (0.86, la * (0.35 + 0.5 * u)), in = 0.5 + 0.5 * la, mix = la * (0.3 + 0.7 * u) * 1.5;
                for (int a = 0; a < sp.slots; a += a == 0 ? 4 : 2)
                {
                    if (! sp.has[a] || ! sp.has[a + 1]) continue;
                    const int b = a + 1; const double cen = a == 0 && sp.has[2] ? 0.5 * s[2] : 0.0, dd = 0.5 * (d[a] + d[b]);
                    const double yl = tap (a, d0), yr = tap (b, d0 * 1.31);
                    fbS[a] += (yr - fbS[a]) * lensK; fbS[b] += (yl - fbS[b]) * lensK;
                    line[a][(size_t) wp] = (float) std::tanh (((s[a] + cen) * 0.7 + dd) * in + fb * fbS[a]);
                    line[b][(size_t) wp] = (float) std::tanh (((s[b] + cen) * 0.7 + dd) * in * 0.8 + fb * fbS[b]);
                    o[a] += yl * mix; o[b] += yr * mix;
                }
                if (++wp >= maxDelay) wp = 0;
                if (filled < maxDelay) ++filled;
            }

            // ---- the tidal note: from the LFE where there is one ----
            subPh += sk::twoPi * 40.0 * (1.0 - 0.35 * u) / sr; if (subPh > sk::twoPi) subPh -= sk::twoPi;
            const double swell = past ? uEnd * uEnd * (under ? eased (1.0 - tPast / (0.05 * sr)) : 1.0) : u * u;
            const double sub = std::sin (subPh) * st.sub * 0.45 * swell * std::min (1.0, src / kSubRef);

            const double dry = (1.0 - u * u * u) * (past ? eased (1.0 - tPast / (0.005 * sr)) : 1.0);
            double pw = 0.0;
            for (int k = 0; k < sp.count; ++k)
            {
                const int c = sp.list[k];
                o[c] += s[c] * dry + (c == kLfe ? 0.0 : d[c]);
                if (sp.has[kLfe]) { if (c == kLfe) o[c] += 1.4 * sub; } else if (c < 2) o[c] += sub;
                if (c != kLfe) pw += o[c] * o[c];
            }
            pw *= 0.5;

            // ---- the level hold ----
            if (! past)
            {
                envP += (pw - envP) / (0.3 * sr);
                const double aim = std::min (2.0, std::max (1.0, 0.6 * src / std::sqrt (envP + 1e-12)));
                agc += (aim - agc) * (aim > agc ? 1.0 / (0.6 * sr) : 1.0 / (0.15 * sr));
            }
            else agc += (1.0 - agc) / (0.5 * sr);

            double g = 1.0;
            if (past)
            {
                const double m = (double) tPast;
                g = std::pow (0.001, m / afterS) * (1.0 + (st.echoG - 1.0) * std::min (1.0, m / (0.05 * sr)));
                if (m >= afterS) g *= std::max (0.0, 1.0 - (m - afterS) / tail);
            }
            if (quickAt >= 0) g *= eased (1.0 - (double) (t - quickAt) / quickN);
            const double e = erodeNow = st.decay * u * u * u;
            // the track hands over to its own fall in 80 ms; let go in the middle of that, its share leaves within 5 ms
            const double hand = std::min (1.0, (double) t / (0.08 * sr));
            const double mine = (1.0 - hand) * (past ? eased (1.0 - tPast / (0.005 * sr)) : 1.0);
            const double up = from >= 1.0 ? 1.0 : from + (1.0 - from) * eased ((double) t / (0.005 * sr));
            for (int k = 0; k < sp.count; ++k)
            {
                const int c = sp.list[k];
                double v = o[c] * agc;
                if (e > 0.001 && c != kLfe) v = erode (v, c, e);
                v = softLimit (v * 0.95 * g * st.outG);
                v = up * (v * hand + x[c] * mine);
                if (std::isfinite (v)) y[c] += v; else on = false;
            }
            ++t; if (past) ++tPast;
        }

    private:
        static constexpr unsigned kStep = 8;             // samples between two looks at the knobs, the rate and the filter
        struct Place { double angle = 0.0; int slot = 0; };
        struct Grain { bool on = false; double p = 0.0; int age = 0, len = 1; };
        struct Dust { bool on = false; double p = 0.0, inc = 1.0, gain = 0.0, ga = 0.0, gb = 0.0; int a = 0, b = 1, age = 0, len = 1; };

        // the knobs may move while it falls (not Fall Time and Pull, which are its clock): 20 ms behind them, so nothing steps
        void followKnobs()
        {
            auto go = [this] (double& v, double w) { v += (w - v) * knobK; if (std::abs (w - v) < 1.0e-6 * std::max (1.0, std::abs (w))) v = w; };
            go (st.redshift, want.redshift); go (st.lens, want.lens); go (st.decay, want.decay); go (st.darkHz, want.darkHz); go (st.disc, want.disc);
            go (st.orbitHz, want.orbitHz); go (st.sub, want.sub); go (st.after, want.after); go (st.echoG, want.echoG); go (st.outG, want.outG);
        }
        void placeSpeakers()
        {
            nRing = 0;
            if (! sp.surround) return;
            const bool rears = sp.has[6];
            const double angle[kLiveCh] = { -30, 30, 0, 0, rears ? -90.0 : -110.0, rears ? 90.0 : 110.0, -150, 150 };
            for (int k = 0; k < sp.count; ++k) if (sp.list[k] != kLfe) { ring[nRing].angle = angle[sp.list[k]] * sk::pi / 180.0; ring[nRing++].slot = sp.list[k]; }
            for (int i = 1; i < nRing; ++i) for (int j = i; j > 0 && ring[j].angle < ring[j - 1].angle; --j) std::swap (ring[j], ring[j - 1]);
        }
        void place (Dust& g, double angle) const
        {
            if (nRing < 3) { const double a = (std::sin (angle) + 1.0) * 0.7853981633974483; g.a = 0; g.b = 1; g.ga = std::cos (a); g.gb = std::sin (a); return; }
            angle = std::remainder (angle, sk::twoPi);
            g.a = ring[0].slot; g.b = ring[1].slot; g.ga = 1.0; g.gb = 0.0;
            for (int i = 0; i < nRing; ++i)
            {
                const auto& p = ring[i]; const auto& q = ring[(i + 1) % nRing];
                double wide = q.angle - p.angle, at = angle - p.angle; if (wide <= 0.0) wide += sk::twoPi; if (at < 0.0) at += sk::twoPi;
                if (at <= wide) { const double a = at / wide * 1.5707963267948966; g.a = p.slot; g.b = q.slot; g.ga = std::cos (a); g.gb = std::sin (a); return; }
            }
        }
        double tap (int c, double back) const
        {
            back = std::max (1.0, std::min (maxDelay - 4.0, back));
            if (back + 1.0 >= (double) filled) return 0.0;   // (before this fall: an older one's sound)
            double rp = wp - back; if (rp < 0.0) rp += maxDelay;
            int i = (int) rp; if (i >= maxDelay) { i -= maxDelay; rp -= maxDelay; }
            const int j = i + 1 >= maxDelay ? 0 : i + 1; const double f = rp - i;
            return line[c][(size_t) i] * (1.0 - f) + line[c][(size_t) j] * f;
        }
        static double softLimit (double x) { const double a = std::abs (x); return a < 0.85 ? x : (x < 0 ? -1.0 : 1.0) * (0.85 + 0.15 * std::tanh ((a - 0.85) / 0.15)); }
        double erode (double x, int c, double e)
        {
            if (--holdN[c] <= 0)
            {
                const double lv = std::pow (2.0, 16.0 - 11.0 * e);
                held[c] = std::round (x * lv) / lv; holdN[c] = std::max (1, (int) ((1.0 + 23.0 * e * e + 3.0 * e * rng.uni()) * holdK));
            }
            if (hole[c] > 0) { --hole[c]; return 0.0; }
            if (rng.uni() < e * e * 0.00012 * holeK) hole[c] = (int) ((0.005 + 0.055 * rng.uni()) * sr);
            return held[c];
        }
        void setFilter (double u)
        {
            const double open = 16000.0, closed = std::min (st.darkHz, open), fc = open * std::pow (closed / open, std::pow (std::min (1.0, u), 1.3)), k = 1.0 / (0.8 + std::min (1.0, u));
            const double g = std::tan (sk::pi * sk::clampd (fc, 20.0, sr * 0.45) / sr);
            a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }

        const Memory* mem = nullptr;
        Speakers sp; Settings st, want; sk::Rng rng;
        double sr = 48000.0, dcR = 0.995, lensK = 0.35, holdK = 1.0, holeK = 1.0, knobK = 0.01;
        double P = 0.0, uNow = 0.0, uEnd = 1.0, rate = 1.0, curve = 0.0, theta = 0.0, subPh = 0.0, erodeNow = 0.0, src = 0.1, envP = 0.0, agc = 1.0, from = 1.0, quickN = 1.0;
        double a1 = 1.0, a2 = 0.0, a3 = 0.0;
        double ic1[kLiveCh] {}, ic2[kLiveCh] {}, dcX[kLiveCh] {}, dcY[kLiveCh] {}, fbS[kLiveCh] {}, held[kLiveCh] {};
        int holdN[kLiveCh] {}, hole[kLiveCh] {};
        long long T0 = 0, t = 0, tPast = 0, quickAt = -1;
        int maxDelay = 16, wp = 0, filled = 0, spawnIn = 0, discIn = 0, nRing = 0;
        unsigned tick = 0;
        bool past = false, under = false;
        Place ring[kLiveCh];
        std::array<Grain, 4> grains; std::array<Dust, 12> dust;
        std::vector<float> line[kLiveCh];
    };

    //==========================================================================
    class Live
    {
    public:
        static constexpr double kMemory = 24.0;          // seconds: the furthest a 30 s fall gets behind the track is 22.5 (Pull 4)
        static constexpr double kLongest = 30.0;         // a fall in beats that would last longer takes the next shorter length

        void prepare (double rate)
        {
            sr = rate; sp.set (3); mem.prepare ((int) (kMemory * sr)); for (auto& f : falls) f.prepare (sr);
            upK = 1.0 - std::exp (-1.0 / (0.001 * sr)); downK = 1.0 - std::exp (-1.0 / (0.03 * sr)); topK = std::exp (-1.0 / (4.0 * sr));
            setSpeakers (3);
            clear();
        }
        void setSpeakers (int mask)                      // (not while audio runs through it: makes room)
        {
            const auto was = sp; sp.set (mask);
            mem.allocate (sp); for (auto& f : falls) f.allocate (sp);
            if (was.count != sp.count || was.slots != sp.slots) clear();
        }
        const Speakers& speakers() const { return sp; }

        // back to the first state, without touching the big memories
        void clear()
        {
            mem.forget(); for (auto& f : falls) f.stop();
            cut = tapped = false; gate = 1.0; gateStep = 1.0; cur = 0; number = 0; asked = 0; since = kLongAgo;
            env = peak = top = pw = pwN = 0.0; quiet = hush = gap = lull = 0; clock = 0; gapAt = -1; heard = wasQuiet = false; fedLen = 0; fedOut = 0.0; left = 0.0; du = 0.0; inBeats = false;
        }

        // ---- from the host and the window ----
        void set (const Settings& s) { st = s; back = s.back; }
        void setSeed (unsigned s) { seed = s; }
        void hold (bool b) { held = b; }                 // Fall or a note is held down
        void start (bool byClick) { if (since > 0.03 * sr) { asked = byClick ? 2 : 1; since = 0; } }      // (two within 30 ms are one)
        void comeBack() { if (cut) { falls[(size_t) cur].land(); falls[(size_t) cur].trackIsBack(); openIn (0.005); } }
        void hush300() { for (auto& f : falls) f.fade (0.3); if (cut) openIn (0.005); asked = 0; }      // the host stopped

        // the host's place, at the first sample of a block
        void transport (double bpm, double ppq, bool playing)
        {
            const double was = beatNow(), per = std::max (1.0, bpm) / 60.0 / sr;
            const bool ran = rolling;
            if (playing && ran && n > 0 && ppq == ppqAt) playing = false;   // (a host that plays without a song position: beats are counted at its tempo)
            rolling = playing; perSample = per; ppqAt = ppq; n = 0;
            if (! falling() || ! inBeats) return;
            if (rolling && ran)
            {
                if (std::abs (ppq - was) > 0.05) landing = std::floor (landing + ppq - was + 0.5);      // the song jumped (a loop): the landing goes with it, on a whole beat
                aim ((landing - ppq) / per);
            }
        }

        bool falling() const { return falls[(size_t) cur].falling(); }
        bool isCut() const { return cut; }               // the track is not heard
        bool sounding() const { for (auto& f : falls) if (f.on) return true; return false; }
        const Fall& current() const { return falls[(size_t) cur]; }
        double secondsLeft() const { return falling() ? left / sr : 0.0; }
        double lengthBeats() const { return beatsLong; }
        double lengthSeconds() const { return secondsLong; }
        int count() const { return number; }

        void process (const double* x, double* y)
        {
            double m = 0.0; for (int k = 0; k < sp.count; ++k) if (sp.list[k] != kLfe) m = std::max (m, std::abs (x[sp.list[k]]));
            env += (m > env ? upK : downK) * (m - env);
            remember (x);
            if (since < kLongAgo) ++since;
            if (asked != 0) { begin (asked == 2); asked = 0; }
            if (cut) returns();
            else if (gate < 1.0) gate = std::min (1.0, gate + gateStep);
            for (int k = 0; k < sp.count; ++k) y[sp.list[k]] = cut ? 0.0 : gate == 1.0 ? x[sp.list[k]] : x[sp.list[k]] * eased (gate);
            if (sounding())
            {
                auto& f = falls[(size_t) cur];
                f.loudness (loud());
                if (f.falling() && left <= 0.0) f.land (true);
                const double u = std::max (0.0, 1.0 - left * du);
                for (auto& q : falls) { q.follow (st); q.next (x, y, u); }
                left -= 1.0;
            }
            ++n;
        }

        // how long the next fall would last
        static double secondsFor (const Settings& s, double bpm, double* beats = nullptr)
        {
            static const int lengths[8] = { 0, 4, 6, 8, 12, 16, 24, 32 };
            const double one = 60.0 / std::max (1.0, bpm);
            int k = std::max (0, std::min (7, s.beats));
            while (k > 1 && lengths[k] * one > kLongest) --k;
            if (beats != nullptr) *beats = lengths[k];
            return k == 0 ? s.length : lengths[k] * one;
        }

    private:
        static constexpr int kLongAgo = 1 << 29;
        double beatNow() const { return ppqAt + (double) n * perSample; }
        double loud() const { return pwN > 1.0 ? std::sqrt (pw / pwN) : 0.0; }
        void openIn (double seconds) { cut = false; tapped = false; gateStep = 1.0 / std::max (1.0, seconds * sr); }
        // (however much the song slows down, the fall never gets further behind the track than the memory goes)
        void aim (double samples) { samples = std::min (samples, (kMemory - 0.5) * sr - falls[(size_t) cur].lag()); const double was = std::max (0.0, 1.0 - left * du); left = std::max (0.0, samples); du = left > 0.0 ? (1.0 - was) / left : 0.0; }

        void begin (bool byClick)
        {
            // the one that falls goes to its last echo; if all three are busy after this one, the oldest echo makes room within 20 ms
            for (auto& f : falls) f.land();
            int k = 0; for (int i = 0; i < kFalls; ++i) { if (! falls[(size_t) i].on) { k = i; break; } if (falls[(size_t) i].age() > falls[(size_t) k].age()) k = i; }
            const double open = cut ? 0.0 : eased (gate);
            cur = k; tapped = byClick;
            falls[(size_t) k].begin (mem, sp, st, seed + 7919u * (unsigned) number++, loud(), open, back == bAtHorizon || (tapped && back == bReleased));
            int busy = 0, old = -1;
            for (int i = 0; i < kFalls; ++i) if (falls[(size_t) i].on) { ++busy; if (i != k && (old < 0 || falls[(size_t) i].age() > falls[(size_t) old].age())) old = i; }
            if (busy == kFalls) falls[(size_t) old].fade (0.02);

            secondsLong = secondsFor (st, perSample * 60.0 * sr, &beatsLong);
            inBeats = beatsLong > 0.0;
            left = std::max (1.0, std::floor (secondsLong * sr + 0.5));
            if (inBeats && rolling)
            {   // the landing is on a whole beat of the song (half-way between two: the later one)
                landing = std::floor (beatNow() + beatsLong + 0.5 + 1.0e-6);
                left = std::max (1.0, (landing - beatNow()) / perSample);
            }
            du = 1.0 / left;
            cut = true; gate = 0.0; quiet = 0; wasQuiet = false; began = mem.now; peak = env; fedLen = 0; hush = 0;
        }

        void returns()
        {
            auto& f = falls[(size_t) cur];
            const int how = tapped && back == bReleased ? (int) bAtHorizon : back;
            const double early = std::floor (0.005 * sr);
            if (how == bReleased) { if (! held) { f.land(); f.trackIsBack(); openIn (0.005); } }
            else if (how == bAtHorizon) { if (! f.falling() || left <= early) openIn (0.005); }        // (open again at the horizon itself)
            else if (! f.on) openIn (0.03);                                                           // the last echo has rung out: back anyway
            else if (! f.falling())
            {   // quiet for 60 ms, then something new
                const double fl = std::max (3.0e-4, peak * 0.03);
                if (! wasQuiet) { quiet = env < fl ? quiet + 1 : 0; wasQuiet = quiet > (int) (0.06 * sr); }
                else if (env > fl * 1.6) openIn (0.0005);
            }
        }

        // What falls. Repeat While Falling: once it has gone quiet, longer than the track's own gaps, what fell so far comes round again until the track sounds.
        void remember (const double* x)
        {
            ++clock; mem.next();
            top = std::max (env, top * topK);
            if (env < std::max (3.0e-4, top * 0.03)) ++lull;
            else
            {
                if (heard && lull > (int) (0.03 * sr) && lull < (int) (1.5 * sr) && (lull >= 0.8 * gap || ! rhythm())) { gap = std::max (lull, rhythm() ? gap : 0); gapAt = clock; }
                lull = 0; heard = true;
            }
            if (falls[(size_t) cur].falling()) peak = std::max (peak, env);
            if (falls[(size_t) cur].falling() && st.loop)
            {
                hush = env < std::max (3.0e-4, peak * 0.03) ? hush + 1 : 0;
                if (fedLen == 0 && hush > (rhythm() ? std::max (0.12 * sr, 1.5 * gap + 0.03 * sr) : 0.12 * sr) && peak > 3.0e-4)
                { fedLen = std::max ((long long) (0.1 * sr), std::min (mem.now - began, (long long) (6.0 * sr))); fedAt = mem.now; fedRound = 0; }
            }
            else { hush = 0; fedLen = 0; }
            fedOut = fedLen > 0 && hush == 0 ? fedOut + 1.0 / (0.01 * sr) : 0.0;
            if (fedOut >= 1.0) { fedLen = 0; fedOut = 0.0; }
            const double g = fedLen > 0 ? 1.0 - fedOut : 0.0;
            // (every round is read from the one before it, so it never grows older than the memory; the first starts with a 1 ms ramp)
            if (fedLen > 0 && mem.now - fedAt >= fedLen) { fedAt += fedLen; ++fedRound; }
            const long long i = mem.now - fedAt; const double ramp = fedRound == 0 ? std::min (1.0, (double) i / (0.001 * sr)) : 1.0;
            double p = 0.0;
            for (int k = 0; k < sp.count; ++k)
            {
                const int c = sp.list[k]; double q = x[c];
                if (g > 0.0) q += g * ramp * mem.at (c, fedAt - fedLen + i);
                mem.write (c, q);
                if (c != kLfe) p += q * q;
            }
            p *= 0.5;
            if (p > 1.0e-7) { const double k = 1.0 / (3.0 * sr); pw += p; pwN += 1.0; if (pwN * k > 1.0) { pw -= pw * k; pwN -= pwN * k; } }
        }

        bool rhythm() const { return gapAt >= 0 && clock - gapAt < (long long) (6.0 * sr); }     // the track has had gaps of its own lately

        static constexpr int kFalls = 3;
        double sr = 48000.0, upK = 0.1, downK = 0.01, topK = 1.0;
        Speakers sp; Memory mem; std::array<Fall, kFalls> falls; Settings st; unsigned seed = 1u;
        int back = 0, cur = 0, number = 0, asked = 0, since = kLongAgo;
        bool held = false, cut = false, tapped = false;
        double gate = 1.0, gateStep = 1.0;
        // the clock of the fall that is falling: samples to the horizon, and how far one of them goes
        double left = 0.0, du = 0.0, landing = 0.0, beatsLong = 0.0, secondsLong = 0.0, perSample = 2.0 / 48000.0, ppqAt = 0.0;
        long long n = 0; bool rolling = false, inBeats = false;
        // listening to the track
        double env = 0.0, peak = 0.0, top = 0.0, pw = 0.0, pwN = 0.0, fedOut = 0.0;
        int quiet = 0, hush = 0, gap = 0, lull = 0;
        long long clock = 0, gapAt = -1, began = 0, fedLen = 0, fedAt = 0; int fedRound = 0; bool heard = false, wasQuiet = false;
    };
}
