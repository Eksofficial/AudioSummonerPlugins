#pragma once

// Deathwatch: four beetles bore patterns into old wood and tap them out. Plain C++ (no JUCE).
//
// A pattern is worked out from a beetle's seed and settings, never stored: the same seed and settings give the same holes
// every time (reference/engine.js is the browser prototype the pattern engine and the sounds were ported from; the test checks
// that they still agree). Holes bored or filled by hand are kept beside the seed they were made on.
//
// Time: with the project playing, the 16th steps come from the host's position, so a render repeats. Stopped, the nest runs only
// with Run on (at the Tempo dial) or, when it starts on a held note, while a note is down.
//
// Food: five built-in sounds made here, a drawn sigil read as a waveform, or a recording in one of four memory slots (one a
// beetle), cut into small bites at its hits.

#include "DeathwatchParams.h"
#include "SkDsp.h"
#include "SkSpatial.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace dw
{
    constexpr int kVars = 8, kSigilN = 256, kSigilSaved = 128, kSlices = 16, kEditSets = 4, kQueue = 512, kVoices = 48;
    constexpr double kSlotSeconds = 10.0;
    constexpr int cmdKnock = 0;

    // ---------- seeded numbers, the same as the prototype's ----------
    inline double hashN (const std::int32_t* a, int n)
    {
        std::uint32_t h = 2166136261u;
        for (int i = 0; i < n; ++i)
        {
            h ^= (std::uint32_t) a[i];
            h *= 16777619u;
            h ^= h >> 13;
            h *= 0x5bd1e995u;
        }
        h ^= h >> 15;
        return (double) h / 4294967296.0;
    }
    inline double hash (int a, int b) { const std::int32_t v[] = { a, b }; return hashN (v, 2); }
    inline double hash (int a, int b, int c) { const std::int32_t v[] = { a, b, c }; return hashN (v, 3); }
    inline double hash (int a, int b, int c, int d) { const std::int32_t v[] = { a, b, c, d }; return hashN (v, 4); }

    // ---------- the settings the patterns depend on ----------
    struct Beetle
    {
        bool on = true, sealed = false;
        int food = 0, loop = 16, seed = 1, stir = 0;
        float appetite = 0.5f, flurry = 0.1f, tune = 0.0f, level = 0.8f;
    };
    struct Nest
    {
        std::array<Beetle, kBeetles> b;
        float answer = 0.35f, restless = 0.25f;
        int phrase = 4;
    };

    struct Hit { bool on = false, answer = false; float vel = 0.0f; std::uint8_t burst = 1, gap = 2; std::uint16_t pick = 0; };
    using Ring32 = std::array<Hit, kMaxSteps>;

    struct Role { double most; int lag; double w[16]; };
    inline const Role kRoles[kBeetles] = {
        { 0.45, 6, { 1.6, 0, 0.1, 0.2, 0.5, 0, 0.3, 0.1, 1.1, 0, 0.4, 0.3, 0.5, 0, 0.45, 0.1 } },
        { 0.6,  3, { 0.3, 0.1, 0.5, 0.2, 1.2, 0, 0.4, 0.7, 0.3, 0.3, 0.8, 0.1, 1.2, 0.2, 0.4, 0.6 } },
        { 0.4,  2, { 0, 0.2, 0.3, 0.9, 0, 0.2, 0.8, 0.2, 0, 0.3, 0.4, 0.9, 0, 0.2, 0.7, 0.5 } },
        { 0.9,  1, { 0.4, 0.5, 0.9, 0.5, 0.4, 0.6, 0.9, 0.4, 0.4, 0.5, 0.9, 0.6, 0.4, 0.6, 0.9, 0.7 } } };

    inline Hit makeHit (const Beetle& b, int i, double vel)
    {
        Hit h;
        h.on = true;
        h.vel = (float) vel;
        const bool flurry = hash (b.seed, i, 3) < (double) b.flurry * 0.75;
        h.burst = (std::uint8_t) (flurry ? 3 + (int) std::floor (hash (b.seed, i, 4) * (2.0 + (double) b.flurry * 4.0)) : 1);
        static constexpr std::uint8_t gaps[4] = { 2, 2, 3, 4 };
        h.gap = gaps[(int) std::floor (hash (b.seed, i, 5) * 4.0)];
        h.pick = (std::uint16_t) std::floor (hash (b.seed, i, 6) * 4096.0);
        return h;
    }

    inline void basePattern (const Nest& s, int bi, Ring32& out)
    {
        const Beetle& b = s.b[(size_t) bi];
        const Role& role = kRoles[bi];
        const int n = std::clamp (b.loop, 1, kMaxSteps);
        out.fill (Hit {});
        const int k = b.appetite <= 0.0f ? 0 : std::max (1, (int) std::floor (std::pow ((double) b.appetite, 1.35) * n * role.most + 0.5));
        // the steps in order of how much this beetle wants them (an insertion sort: stable, and no allocation)
        std::array<double, kMaxSteps> score {};
        std::array<int, kMaxSteps> order {};
        for (int i = 0; i < n; ++i)
        {
            const double v = role.w[i % 16] * 0.9 + hash (b.seed, i, 1) * 1.15;
            int j = i;
            while (j > 0 && score[(size_t) (j - 1)] < v) { score[(size_t) j] = score[(size_t) (j - 1)]; order[(size_t) j] = order[(size_t) (j - 1)]; --j; }
            score[(size_t) j] = v; order[(size_t) j] = i;
        }
        for (int j = 0; j < std::min (k, n); ++j)
        {
            const int i = order[(size_t) j];
            out[(size_t) i] = makeHit (b, i, 0.55 + 0.45 * std::min (1.0, role.w[i % 16] * 0.55 + hash (b.seed, i, 2) * 0.6));
        }
        // Stirred: each time moves one hole to an empty step.
        for (int j = 1; j <= b.stir && k > 0; ++j)
        {
            int filled = 0;
            for (int i = 0; i < n; ++i) filled += out[(size_t) i].on ? 1 : 0;
            if (filled == 0 || filled >= n) break;
            int from = (int) (hash (b.seed, j, 51) * filled), to = (int) (hash (b.seed, j, 52) * (n - filled));
            int a = -1, z = -1;
            for (int i = 0; i < n; ++i)
            {
                if (out[(size_t) i].on) { if (from-- == 0) a = i; }
                else if (to-- == 0) z = i;
            }
            if (a >= 0 && z >= 0) { out[(size_t) z] = makeHit (b, z, out[(size_t) a].vel); out[(size_t) a] = Hit {}; }
        }
    }

    // One pass of a beetle's loop, before the holes made by hand.
    inline void pattern (const Nest& s, int bi, int pass, Ring32& out)
    {
        const Beetle& b = s.b[(size_t) bi];
        const int n = std::clamp (b.loop, 1, kMaxSteps);
        basePattern (s, bi, out);

        // Answer: a beetle repeats what the one above it just tapped, a little later.
        if (bi > 0 && s.answer > 0.0f && s.b[(size_t) (bi - 1)].on && b.appetite > 0.0f)
        {
            Ring32 lead;
            basePattern (s, bi - 1, lead);
            const int leadN = std::clamp (s.b[(size_t) (bi - 1)].loop, 1, kMaxSteps);
            for (int i = 0; i < leadN; ++i)
            {
                if (! lead[(size_t) i].on || hash (b.seed, i, 7) >= (double) s.answer * 0.8) continue;
                const int at = (i + kRoles[bi].lag) % n;
                if (out[(size_t) at].on) continue;
                Hit h = makeHit (b, at, (double) lead[(size_t) i].vel * 0.6);
                h.answer = true;
                out[(size_t) at] = h;
            }
        }

        // Restless: later passes of the phrase wander. A sealed beetle never does.
        const int phrase = std::max (1, s.phrase);
        const int v = pass % phrase;
        if (v > 0 && ! b.sealed && s.restless > 0.0f)
        {
            const Ring32 src = out;
            for (int i = 0; i < n; ++i)
            {
                if (hash (b.seed, i, v, 11) >= (double) s.restless * 0.45) continue;
                if (src[(size_t) i].on)
                {
                    const int to = (i + (hash (b.seed, i, v, 12) < 0.5 ? n - 1 : 1)) % n;
                    if (! out[(size_t) to].on) out[(size_t) to] = src[(size_t) i];
                    out[(size_t) i] = Hit {};
                }
                else if (hash (b.seed, i, v, 13) < 0.3 && b.appetite > 0.0f)
                    out[(size_t) i] = makeHit (b, i + 64 * v, 0.4);
            }
            if (v == phrase - 1)                     // the last pass: a small scramble at the end
                for (int i = std::max (0, n - 4); i < n; ++i)
                    if (out[(size_t) i].on && hash (b.seed, i, v, 14) < (double) s.restless)
                    {
                        out[(size_t) i].burst = (std::uint8_t) (3 + (int) std::floor (hash (b.seed, i, 15) * 3.0));
                        out[(size_t) i].gap = 3;
                    }
        }
    }

    // ---------- the food ----------
    struct XorShift
    {
        std::uint32_t s;
        explicit XorShift (std::uint32_t seed) : s (seed != 0u ? seed : 1u) {}
        double operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double) s / 4294967296.0; }
    };

    struct Band
    {
        double sr, z1 = 0.0, z2 = 0.0;
        double operator() (double x, double f, double q)
        {
            const double w = sk::twoPi * std::min (f, sr * 0.45) / sr, al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
            const double b0 = al / a0, a1 = -2.0 * std::cos (w) / a0, a2 = (1.0 - al) / a0;
            const double y = b0 * x + z1;
            z1 = -a1 * y + z2;
            z2 = -b0 * x - a2 * y;
            return y;
        }
    };

    inline void normalise (float* buf, int n, float peak)
    {
        if (n <= 0) return;
        double dc = 0.0;
        for (int i = 0; i < n; ++i) dc += buf[i];
        dc /= n;
        float m = 0.0f;
        for (int i = 0; i < n; ++i) { buf[i] = (float) (buf[i] - dc); m = std::max (m, std::abs (buf[i])); }
        if (m > 1.0e-6f) for (int i = 0; i < n; ++i) buf[i] *= peak / m;
        const int f = std::min (n >> 1, 96);
        for (int i = 0; i < f; ++i) buf[n - 1 - i] *= (float) i / (float) f;
        for (int i = 0; i < std::min (8, n); ++i) buf[i] *= (float) i / 8.0f;
    }

    inline void makeFood (int food, int v, double sr, std::vector<float>& out)
    {
        XorShift r ((std::uint32_t) (7919 + v * 104729 + food * 31337));
        const double tp = sk::twoPi;
        if (food == fKnock)
        {
            out.assign ((size_t) (sr * 0.36), 0.0f);
            const double f = 92.0 + r() * 34.0;
            Band lp { sr };
            double p1 = 0.0, p2 = 0.0, p3 = 0.0;
            for (size_t i = 0; i < out.size(); ++i)
            {
                const double t = (double) i / sr, bend = 1.0 + 0.5 * std::exp (-t / 0.008);
                p1 += tp * f * bend / sr; p2 += tp * f * 2.17 * bend / sr; p3 += tp * f * 3.93 / sr;
                const double n = (r() * 2.0 - 1.0) * std::exp (-t / 0.0025);
                out[i] = (float) (std::sin (p1) * std::exp (-t / 0.085) + 0.5 * std::sin (p2) * std::exp (-t / 0.038)
                                  + 0.28 * std::sin (p3) * std::exp (-t / 0.018) + 2.2 * lp (n, 1500.0, 0.8));
            }
            normalise (out.data(), (int) out.size(), 0.95f);
            return;
        }
        if (food == fTick)
        {
            out.assign ((size_t) (sr * 0.055), 0.0f);
            const double f = 2100.0 + r() * 900.0, lo = 380.0 + r() * 160.0;
            double prev = 0.0;
            for (size_t i = 0; i < out.size(); ++i)
            {
                const double t = (double) i / sr, n = r() * 2.0 - 1.0;
                out[i] = (float) (0.9 * (n - prev) * std::exp (-t / 0.0009)
                                  + std::sin (tp * f * t) * std::exp (-t / 0.0045)
                                  + 0.45 * std::sin (tp * f * 1.63 * t) * std::exp (-t / 0.0022)
                                  + 0.6 * std::sin (tp * lo * t) * std::exp (-t / 0.008));
                prev = n;
            }
            normalise (out.data(), (int) out.size(), 0.8f);
            return;
        }
        if (food == fRasp)
        {
            const double len = 0.09 + r() * 0.14;
            out.assign ((size_t) (sr * len), 0.0f);
            Band bp { sr };
            const double f0 = 800.0 + r() * 1400.0, f1 = 1200.0 + r() * 2200.0, teeth = 55.0 + r() * 90.0;
            double ph = 0.0;
            for (size_t i = 0; i < out.size(); ++i)
            {
                const double u = (double) i / (double) out.size();
                ph += teeth * (1.0 + 0.5 * u) / sr;
                if (ph >= 1.0) ph -= 1.0;
                const double env = std::min (1.0, u * 9.0) * std::pow (1.0 - u, 0.8);
                const double n = (r() * 2.0 - 1.0) * std::exp (-ph * 9.0);
                out[i] = (float) (bp (n, f0 + (f1 - f0) * u, 3.5) * env);
            }
            normalise (out.data(), (int) out.size(), 0.55f);
            return;
        }
        if (food == fNail)
        {
            out.assign ((size_t) (sr * 0.16), 0.0f);
            static constexpr double fs[8] = { 2637, 3136, 3520, 4186, 4699, 5274, 2349, 3951 };
            const double f = fs[v % 8];
            for (size_t i = 0; i < out.size(); ++i)
            {
                const double t = (double) i / sr;
                const double n = r() * 2.0 - 1.0;
                out[i] = (float) (std::sin (tp * f * t) * std::exp (-t / 0.032)
                                  + 0.4 * std::sin (tp * f * 1.506 * t) * std::exp (-t / 0.014)
                                  + 0.2 * std::sin (tp * f * 2.41 * t) * std::exp (-t / 0.006)
                                  + 0.5 * n * std::exp (-t / 0.0004));
            }
            normalise (out.data(), (int) out.size(), 0.5f);
            return;
        }
        // sawdust: a handful of tiny grains
        out.assign ((size_t) (sr * 0.11), 0.0f);
        const int grains = 5 + (int) std::floor (r() * 9.0);
        for (int g = 0; g < grains; ++g)
        {
            const int at = (int) std::floor (std::pow (r(), 1.6) * (double) out.size() * 0.85);
            const double a = 0.25 + r() * 0.75;
            Band bp { sr };
            const double f = 1800.0 + r() * 6000.0;
            const int L = (int) std::floor (sr * (0.001 + r() * 0.004));
            for (int i = 0; i < L * 3 && at + i < (int) out.size(); ++i)
            {
                const double n = (r() * 2.0 - 1.0) * std::exp (-(double) i / (L * 0.5));
                out[(size_t) (at + i)] += (float) (a * bp (n, f, 2.0));
            }
        }
        normalise (out.data(), (int) out.size(), 0.6f);
    }

    // the sigil before one is drawn
    inline void defaultSigil (std::array<float, kSigilN>& t)
    {
        for (int i = 0; i < kSigilN; ++i)
            t[(size_t) i] = (float) (std::sin (i / 256.0 * sk::twoPi) + 0.5 * std::sin (i / 256.0 * sk::twoPi * 5.0));
    }

    // A drawn sigil read as a waveform. `out` already has its length, so this never allocates.
    inline int sigilLength (int v, double sr) { return (int) std::floor (sr * (0.07 + 0.025 * (v % 4))); }
    inline void makeSigil (const std::array<float, kSigilN>& table, int v, double sr, std::vector<float>& out)
    {
        static constexpr double freqs[8] = { 196, 262, 330, 392, 523, 147, 660, 440 };
        double ph = 0.0;
        for (size_t i = 0; i < out.size(); ++i)
        {
            const double t = (double) i / sr;
            ph += freqs[v % 8] * (1.0 + 1.4 * std::exp (-t / 0.006)) / sr;
            ph -= std::floor (ph);
            const double x = ph * kSigilN;
            const int a = (int) x % kSigilN, b = (a + 1) % kSigilN;
            const double fr = x - std::floor (x);
            out[i] = (float) ((table[(size_t) a] * (1.0 - fr) + table[(size_t) b] * fr) * std::exp (-t / (0.018 + 0.006 * (v % 4))));
        }
        normalise (out.data(), (int) out.size(), 0.6f);
    }

    // ---------- the settings and what is saved, shared with the window and the MIDI file ----------
    inline void nestFrom (const float* v, Nest& nest)
    {
        for (int i = 0; i < kBeetles; ++i)
        {
            Beetle& b = nest.b[(size_t) i];
            auto p = [&] (int which) { return v[beetleParam (i, which)]; };
            b.on = p (bOn) > 0.5f;
            b.food = std::clamp ((int) std::lround (p (bFood)), 0, kFoods - 1);
            b.appetite = std::clamp (p (bAppetite) * 0.01f, 0.0f, 1.0f);
            b.flurry = std::clamp (p (bFlurry) * 0.01f, 0.0f, 1.0f);
            b.tune = p (bTune);
            b.loop = std::clamp ((int) std::lround (p (bLoop)), 5, kMaxSteps);
            b.level = std::clamp (p (bLevel) * 0.01f, 0.0f, 1.0f);
            b.seed = (int) std::lround (p (bSeed));
            b.sealed = p (bSeal) > 0.5f;
            b.stir = std::clamp ((int) std::lround (p (bStir)), 0, 999);
        }
        nest.answer = v[pAnswer] * 0.01f;
        nest.restless = v[pRestless] * 0.01f;
        nest.phrase = kPhraseOf[std::clamp ((int) std::lround (v[pPhrase]), 0, 3)];
    }

    // Holes bored or filled by hand, kept for the last few seeds they were made on.
    struct EditSet { int seed = 0; std::uint32_t on = 0, off = 0, used = 0; };
    using Edits = std::array<std::array<EditSet, kEditSets>, kBeetles>;
    struct Saved { Edits edits; std::array<float, kSigilN> sigil {}; bool hasSigil = false; };

    inline void applyEdits (const Edits& edits, const Nest& nest, int bi, Ring32& out)
    {
        const Beetle& b = nest.b[(size_t) bi];
        for (const EditSet& e : edits[(size_t) bi])
        {
            if (e.seed != b.seed) continue;
            for (int i = 0; i < b.loop; ++i)
            {
                const std::uint32_t bit = 1u << i;
                if ((e.off & bit) != 0u) out[(size_t) i] = Hit {};
                else if ((e.on & bit) != 0u && ! out[(size_t) i].on) out[(size_t) i] = makeHit (b, i, 0.85);
            }
            return;
        }
    }

    // The saved text: "dw1", a " h:beetle,seed,bored,filled" for each set of holes and " s:" with the sigil's 128 points.
    // What it cannot read it leaves out.
    inline void parseSaved (const std::string& text, Saved& out)
    {
        for (auto& b : out.edits) for (auto& e : b) e = {};
        out.hasSigil = false;
        std::array<int, kBeetles> used {};
        if (text.compare (0, 3, "dw1") != 0) return;
        const char* p = text.c_str() + 3;
        while (*p != 0)
        {
            while (*p == ' ') ++p;
            char* end = nullptr;
            if (p[0] == 'h' && p[1] == ':')
            {
                p += 2;
                const long bi = std::strtol (p, &end, 10); if (end == p || *end != ',') break; p = end + 1;
                const long seed = std::strtol (p, &end, 10); if (end == p || *end != ',') break; p = end + 1;
                const unsigned long on = std::strtoul (p, &end, 10); if (end == p || *end != ',') break; p = end + 1;
                const unsigned long off = std::strtoul (p, &end, 10); if (end == p) break; p = end;
                if (bi >= 0 && bi < kBeetles && used[(size_t) bi] < kEditSets && seed > 0)
                    out.edits[(size_t) bi][(size_t) used[(size_t) bi]++] = { (int) seed, (std::uint32_t) on, (std::uint32_t) off, 0 };
            }
            else if (p[0] == 's' && p[1] == ':')
            {
                p += 2;
                std::array<float, kSigilSaved> pts {};
                int n = 0;
                while (n < kSigilSaved)
                {
                    const long v = std::strtol (p, &end, 10);
                    if (end == p) break;
                    pts[(size_t) n++] = (float) std::clamp (v, -100L, 100L) / 100.0f;
                    p = end;
                    if (*p != ',') break;
                    ++p;
                }
                if (n == kSigilSaved)
                {
                    for (int i = 0; i < kSigilN; ++i)
                        out.sigil[(size_t) i] = 0.5f * (pts[(size_t) (i / 2)] + pts[(size_t) std::min (kSigilSaved - 1, (i + 1) / 2)]);
                    out.hasSigil = true;
                }
            }
            else break;
        }
    }
    inline std::string sigilText (const std::array<float, kSigilSaved>& pts)
    {
        std::string s = " s:";
        char t[16];
        for (int i = 0; i < kSigilSaved; ++i)
        {
            std::snprintf (t, sizeof (t), "%s%d", i > 0 ? "," : "", (int) std::lround (std::clamp (pts[(size_t) i], -1.0f, 1.0f) * 100.0f));
            s += t;
        }
        return s;
    }

    inline std::string savedText (const Saved& v)
    {
        std::string s = "dw1";
        char t[64];
        for (int bi = 0; bi < kBeetles; ++bi)
            for (const EditSet& e : v.edits[(size_t) bi])
                if (e.seed > 0 && (e.on | e.off) != 0u)
                {
                    std::snprintf (t, sizeof (t), " h:%d,%d,%u,%u", bi, e.seed, (unsigned) e.on, (unsigned) e.off);
                    s += t;
                }
        if (v.hasSigil)
        {
            std::array<float, kSigilSaved> pts;
            for (int i = 0; i < kSigilSaved; ++i) pts[(size_t) i] = v.sigil[(size_t) (i * 2)];
            s += sigilText (pts);
        }
        return s;
    }

    // Bore (on) or fill one step of a beetle's ring, on the seed it has now. The newest four seeds are kept for each.
    inline void setHole (Saved& v, int bi, int seed, int step, bool on)
    {
        if (bi < 0 || bi >= kBeetles || step < 0 || step >= kMaxSteps || seed <= 0) return;
        auto& sets = v.edits[(size_t) bi];
        int at = -1;
        for (int i = 0; i < kEditSets; ++i) if (sets[(size_t) i].seed == seed) at = i;
        EditSet e { seed, 0u, 0u, 0u };
        if (at >= 0) e = sets[(size_t) at]; else at = 0;           // a new seed pushes out the oldest
        const std::uint32_t bit = 1u << step;
        if (on) { e.on |= bit; e.off &= ~bit; }
        else    { e.off |= bit; e.on &= ~bit; }
        for (int i = at; i + 1 < kEditSets; ++i) sets[(size_t) i] = sets[(size_t) (i + 1)];   // the newest goes last
        sets[kEditSets - 1] = e;
    }

    //==========================================================================
    class Dsp
    {
    public:
        struct ViewBeetle
        {
            int steps = 16, lastStep = -1;
            unsigned taps = 0;                                   // counts every tap that sounded
            std::array<std::uint8_t, kMaxSteps> vel {}, burst {}, answer {};
            bool own = false;                                    // its memory slot holds a recording
        };
        struct View
        {
            int step = -1;                                       // the 16th running now, -1 when still
            double stepsNow = 0.0;                               // the same with its fraction
            double stepsPerSecond = 0.0;
            bool running = false, omen = false;
            unsigned knocks = 0;
            std::array<ViewBeetle, kBeetles> b;
        };

        Dsp() { for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def; defaultSigil (saved.sigil); }
        // Lock Randomness restarts from a clean copy: what is yours (the holes, the sigil, the recordings) stays.
        Dsp& operator= (const Dsp&) { reset(); return *this; }

        void prepare (double sampleRate)
        {
            sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
            for (int f = 0; f <= fSawdust; ++f)
                for (int v = 0; v < kVars; ++v) makeFood (f, v, sr, foods[(size_t) f][(size_t) v]);
            for (int v = 0; v < kVars; ++v)
            {
                foods[fSigil][(size_t) v].assign ((size_t) sigilLength (v, sr), 0.0f);
                makeSigil (saved.sigil, v, sr, foods[fSigil][(size_t) v]);
            }
            cap = (int) (kSlotSeconds * sr);
            hop = std::max (64, (int) std::floor (sr * 0.006));
            envTmp.assign ((size_t) (cap / hop + 2), 0.0f);
            if ((int) mAudio.size() != kBeetles * cap) { mAudio.assign ((size_t) (kBeetles * cap), 0.0f); mMeta.assign (kBeetles * 3, 0.0f); }
            for (auto& s : slices) s = {};
            spatial.prepare (sr);
            placeBeds();
            fdn.prepare (sr, 1.2);
            woodKey = -1;
            memorySwapped();
            reset();
        }

        void reset()
        {
            for (auto& v : voices) v.on = false;
            nQueue = 0;
            now = 0;
            freeSteps = 0.0;
            lastStep = -1;
            wasRunning = false;
            held = 0; heldNote = 60; heldVel = 1.0f;
            for (auto& r : res) r.z1 = r.z2 = 0.0;
            fdn.restart();
            spatial.reset();
            noise = XorShift (4242u);
            smHollow = prm[pHollow] * 0.01f; smCrypt = prm[pCrypt] * 0.01f; smGain = gainOf();
            omenBar = false;
            for (auto& t : taps) t = 0;
            for (auto& l : lastTap) l = -1;
            knockCount = 0;
        }

        void regenerate (unsigned) {}
        int getLatencySamples() const { return 0; }
        double stepsNow() const { return position; }

        void setOutput (sk::OutMode m, double lfeAmount)
        {
            spatial.setMode (m);
            spatial.setLfe (lfeAmount);
            placeBeds();
        }

        void setParams (const float* v)
        {
            takeStaged();
            std::copy (v, v + kNumParams, prm.begin());
            nestFrom (prm.data(), nest);
            const int w = std::clamp ((int) std::lround (prm[pWood]), 0, 3);
            if (w != woodKey) setWood (w);
        }

        void setTransport (double bpm, double ppq, bool playing)
        {
            hostBpm = bpm > 1.0 ? bpm : 120.0;
            hostPlaying = playing;
            hostPpq = ppq;
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            if (type == 1)
            {
                if (held++ == 0 && ! hostPlaying) freeSteps = 0.0, lastStep = -1;
                heldNote = d1; heldVel = 0.4f + 0.6f * (float) d2 / 127.0f;
            }
            else if (type == 2) held = std::max (0, held - 1);
            else if (type == 3) held = 0;
        }

        void command (int c) { if (c == cmdKnock) threeKnocks (now + 64, (int) (sr * 0.42)); }

        // ---------- the recordings, one a beetle (saved with the session) ----------
        int memSlots() const { return kBeetles; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool) {}
        void memorySwapped()
        {
            if (cap <= 0) return;
            if ((int) mAudio.size() < kBeetles * cap || (int) mMeta.size() < kBeetles * 3)
            {
                mAudio.assign ((size_t) (kBeetles * cap), 0.0f);
                mMeta.assign (kBeetles * 3, 0.0f);
            }
            for (auto& v : voices) if (v.on && v.own) v.on = false;
            for (int s = 0; s < kBeetles; ++s) slice (s);
        }
        int numSlices (int slot) const { return slices[(size_t) slot].n; }
        // the kit's packed memory (the slots one after another; meta = rate, slots, then length, peak, flag each), for a render
        void loadPacked (const std::vector<float>& audio, const std::vector<float>& meta)
        {
            std::fill (mAudio.begin(), mAudio.end(), 0.0f); std::fill (mMeta.begin(), mMeta.end(), 0.0f);
            if (meta.size() >= 2)
            {
                const double ratio = meta[0] > 1000.0f ? (double) meta[0] / sr : 1.0;
                size_t off = 0;
                for (int s = 0; s < std::min ((int) meta[1], kBeetles) && (size_t) (2 + s * 3 + 2) < meta.size(); ++s)
                {
                    const int n = (int) meta[(size_t) (2 + s * 3)];
                    if (n < 0 || off + (size_t) n > audio.size()) break;
                    const int outLen = std::min (cap, (int) (n / ratio));
                    if (outLen > 0) sk::resampleSinc (audio.data() + off, n, ratio, mAudio.data() + (size_t) s * (size_t) cap, outLen);
                    mMeta[(size_t) (s * 3)] = (float) outLen; mMeta[(size_t) (s * 3 + 1)] = meta[(size_t) (3 + s * 3)]; mMeta[(size_t) (s * 3 + 2)] = outLen > 0 ? 1.0f : 0.0f;
                    off += (size_t) n;
                }
            }
            memorySwapped();
        }

        // ---------- what is yours: the holes and the sigil (saved with the session, presets leave it) ----------
        std::string saveExtra() const { return savedText (saved); }

        bool loadExtra (const std::string& text)
        {
            if (stagedReady.load (std::memory_order_acquire)) return false;
            parseSaved (text, staged);
            stagedReady.store (true, std::memory_order_release);
            return true;
        }

        // The holes a beetle shows and plays in one pass: the seed's pattern with what was bored or filled by hand.
        void holes (int bi, int pass, Ring32& out) const
        {
            pattern (nest, bi, pass, out);
            applyEdits (saved.edits, nest, bi, out);
        }

        const Nest& settings() const { return nest; }

        void fillView (View& v) const
        {
            v.running = wasRunning;
            v.step = wasRunning ? lastStep : -1;
            v.stepsNow = wasRunning ? position : 0.0;
            v.stepsPerSecond = stepRate * sr;
            v.omen = omenBar && wasRunning;
            v.knocks = knockCount;
            for (int bi = 0; bi < kBeetles; ++bi)
            {
                ViewBeetle& o = v.b[(size_t) bi];
                const Beetle& b = nest.b[(size_t) bi];
                o.steps = b.loop;
                o.taps = taps[(size_t) bi];
                o.lastStep = lastTap[(size_t) bi];
                o.own = slices[(size_t) bi].n > 0;
                Ring32 r;
                holes (bi, v.step >= 0 ? v.step / b.loop : 0, r);
                for (int i = 0; i < kMaxSteps; ++i)
                {
                    const Hit& h = r[(size_t) i];
                    o.vel[(size_t) i] = h.on ? (std::uint8_t) std::max (1, (int) std::lround (h.vel * 255.0f)) : (std::uint8_t) 0;
                    o.burst[(size_t) i] = h.on ? h.burst : (std::uint8_t) 0;
                    o.answer[(size_t) i] = h.on && h.answer ? 1 : 0;
                }
            }
        }

        // out: L R C LFE Ls Rs Lsr Rsr
        void process (double, double, double* out)
        {
            advance();
            for (int q = 0; q < nQueue;)
                if (queue[(size_t) q].at <= now) { start (queue[(size_t) q]); queue[(size_t) q] = queue[(size_t) --nQueue]; }
                else ++q;

            spatial.begin (bus);
            for (auto& v : voices)
            {
                if (! v.on) continue;
                const int k = (int) v.pos;
                if (k >= v.end - 1) { v.on = false; continue; }
                const float x0 = v.data[v.rev ? v.len - 1 - k : k], x1 = v.data[v.rev ? v.len - 2 - k : k + 1];
                float x = x0 + (x1 - x0) * (float) (v.pos - k);
                if (v.end < v.len && k > v.end - 64) x *= (float) (v.end - k) / 64.0f;
                if (v.own)                       // a bite out of a recording: ease its two ends
                {
                    if (v.pos < 24.0) x *= (float) (v.pos / 24.0);
                    if (k > v.end - 96) x *= (float) std::max (0, v.end - k) / 96.0f;
                }
                bus.add (x, v.pan);
                v.pos += v.rate;
            }

            // Rot also sheds dust.
            const float rot = prm[pRot] * 0.01f;
            if (wasRunning && rot > 0.0f && noise() < rot * 22.0 / sr)
            {
                const double d = (noise() - 0.5) * 0.5;
                bus.add (d * noise(), bedL);
                bus.add (d * noise(), bedR);
            }

            smHollow += (prm[pHollow] * 0.01f - smHollow) * 0.002f;
            smCrypt += (prm[pCrypt] * 0.01f - smCrypt) * 0.002f;
            smGain += (gainOf() - smGain) * 0.002f;

            // the timber rings in front
            const double mono = bus.sum() * 0.5;
            double wl = 0.0, wr = 0.0;
            for (int m = 0; m < nRes; ++m)
            {
                Res& f = res[(size_t) m];
                const double y = f.b0 * mono + f.z1;
                f.z1 = -f.a1 * y + f.z2;
                f.z2 = -f.b0 * mono - f.a2 * y;
                wl += y * 2.6 * f.l; wr += y * 2.6 * f.r;
            }
            bus.add (wl * smHollow, bedL);
            bus.add (wr * smHollow, bedR);

            // the stone room
            {
                double lines[sk::Fdn8::NF], rl = 0.0, rr = 0.0;
                if ((now & 63) == 0) fdn.set (0.45 + 0.4 * smCrypt, 0.35 + 2.6 * smCrypt, 5200.0, 0.6);
                fdn.processMulti ((bus.sum()) * 0.45, lines, rl, rr);
                const double wet = smCrypt * 0.9;
                for (auto& x : lines) x *= wet;
                spatial.reverb (bus, lines, rl * wet, rr * wet);
            }

            spatial.render (bus, out);
            const bool surround = ! spatial.stereo() && ! spatial.binaural();
            for (int c = 0; c < sk::MaxOut; ++c)
                if (c != 3 || surround) out[c] = std::tanh (out[c] * smGain);
            ++now;
        }

    private:
        struct Event { long long at; int beetle, step, pick, food; float vel, tune, cut; bool rev, omen; };
        struct Voice { const float* data = nullptr; int len = 0, end = 0; double pos = 0.0, rate = 1.0; sk::Pan pan; bool on = false, rev = false, own = false; long long born = 0; };
        struct Slice { int start = 0, len = 0; float gain = 1.0f; };
        struct Slices { std::array<Slice, kSlices> s; int n = 0; };
        struct Res { double b0 = 0.0, a1 = 0.0, a2 = 0.0, z1 = 0.0, z2 = 0.0, l = 1.0, r = 1.0; };

        void placeBeds() { spatial.bed (bedL, -1, 1.0, 0.0); spatial.bed (bedR, 1, 0.0, 1.0); }
        float gainOf() const { return 1.52f * (float) std::pow (10.0, prm[pVolume] / 20.0); }

        void takeStaged()
        {
            if (! stagedReady.load (std::memory_order_acquire)) return;
            saved.edits = staged.edits;
            saved.hasSigil = staged.hasSigil;
            if (staged.hasSigil) saved.sigil = staged.sigil; else defaultSigil (saved.sigil);
            for (int v = 0; v < kVars; ++v)
                if (! foods[fSigil][(size_t) v].empty())
                {
                    for (auto& vo : voices) if (vo.on && vo.data == foods[fSigil][(size_t) v].data()) vo.on = false;
                    makeSigil (saved.sigil, v, sr, foods[fSigil][(size_t) v]);
                }
            stagedReady.store (false, std::memory_order_release);
        }

        // Cut a slot's recording into small mouthfuls at its onsets.
        void slice (int slot)
        {
            Slices& out = slices[(size_t) slot];
            out.n = 0;
            const int len = std::clamp ((int) mMeta[(size_t) (slot * 3)], 0, cap);
            if (len < 64) return;
            const float* d = mAudio.data() + (size_t) slot * (size_t) cap;
            const int frames = std::min ((int) envTmp.size(), len / hop);
            float top = 1.0e-9f;
            for (int i = 0; i < frames; ++i)
            {
                double e = 0.0;
                for (int j = 0; j < hop; ++j) e += (double) d[i * hop + j] * d[i * hop + j];
                envTmp[(size_t) i] = (float) std::sqrt (e / hop);
                top = std::max (top, envTmp[(size_t) i]);
            }
            // the strongest rises, at least 12 hops apart
            std::array<float, kSlices> rise {};
            std::array<int, kSlices> at {};
            int n = 0, last = -100;
            for (int i = 1; i < frames; ++i)
            {
                const float r = envTmp[(size_t) i] - envTmp[(size_t) (i - 1)];
                if (r <= top * 0.07f || i - last <= 12) continue;
                last = i;
                int j = n < kSlices ? n++ : kSlices - 1;
                if (j == kSlices - 1 && n == kSlices && rise[(size_t) j] >= r) continue;
                while (j > 0 && rise[(size_t) (j - 1)] < r) { rise[(size_t) j] = rise[(size_t) (j - 1)]; at[(size_t) j] = at[(size_t) (j - 1)]; --j; }
                rise[(size_t) j] = r; at[(size_t) j] = std::max (0, i * hop - hop);
            }
            for (int k = 0; n < 12 && k < 64; ++k)
            {
                const int p = (int) std::floor (hash (k, len, 99) * len * 0.95);
                double e = 0.0;
                for (int j = p; j < std::min (len, p + hop); ++j) e += std::abs (d[j]);
                if (e / hop > top * 0.08) at[(size_t) n++] = p;
            }
            if (n == 0) at[(size_t) n++] = 0;
            static constexpr double lens[4] = { 0.04, 0.07, 0.12, 0.2 };
            for (int k = 0; k < n; ++k)
            {
                Slice s;
                s.start = std::min (at[(size_t) k], len - 64);
                s.len = std::min (len - s.start, std::max (64, (int) std::floor (sr * lens[k % 4])));
                float m = 0.0f;
                for (int i = 0; i < s.len; ++i) m = std::max (m, std::abs (d[s.start + i]));
                if (m < 1.0e-4f) continue;
                s.gain = std::min (8.0f, 0.8f / m);
                out.s[(size_t) out.n++] = s;
            }
        }

        void setWood (int w)
        {
            woodKey = w;
            struct Mode { double f, q; };
            static constexpr Mode modes[4][5] = {
                { { 118, 16 }, { 247, 20 }, { 433, 18 }, { 712, 14 }, { 0, 0 } },
                { { 84, 22 }, { 151, 26 }, { 268, 24 }, { 397, 18 }, { 615, 14 } },
                { { 167, 10 }, { 322, 13 }, { 548, 12 }, { 904, 10 }, { 0, 0 } },
                { { 352, 26 }, { 641, 30 }, { 1178, 28 }, { 1930, 22 }, { 0, 0 } } };
            nRes = 0;
            for (int i = 0; i < 5; ++i)
            {
                const Mode& m = modes[w][i];
                if (m.f <= 0.0) break;
                const double om = sk::twoPi * m.f / sr, al = std::sin (om) / (2.0 * m.q), a0 = 1.0 + al;
                Res& r = res[(size_t) nRes++];
                r = {};
                r.b0 = al / a0; r.a1 = -2.0 * std::cos (om) / a0; r.a2 = (1.0 - al) / a0;
                r.l = i % 2 ? 0.45 : 1.0; r.r = i % 2 ? 1.0 : 0.55;
            }
        }

        void push (const Event& e) { if (nQueue < kQueue) queue[(size_t) nQueue++] = e; }

        void threeKnocks (long long from, int gap)
        {
            for (int k = 0; k < 3; ++k) push ({ from + (long long) k * gap, 0, -1, 3, fKnock, 1.0f, -3.0f, 1.0f, false, true });
        }

        // Where the nest is in 16ths, and whether it runs at all.
        void advance()
        {
            const bool note = (int) std::lround (prm[pStart]) == startNote;
            const bool run = prm[pRun] > 0.5f;
            bool running;
            double bpm;
            if (hostPlaying)
            {
                running = note ? held > 0 : true;
                bpm = hostBpm;
                position = hostPpq * 4.0;
                hostPpq += bpm / 60.0 / sr;
                freeSteps = 0.0;
            }
            else
            {
                running = run || (note && held > 0);
                bpm = run ? (double) prm[pTempo] : hostBpm;
                if (running && ! wasRunning) { freeSteps = 0.0; lastStep = -1; }
                position = freeSteps;
                if (running) freeSteps += bpm / 60.0 * 4.0 / sr;
            }
            stepRate = bpm / 60.0 * 4.0 / sr;
            if (! running)
            {
                if (wasRunning) { dropTaps(); lastStep = -1; omenBar = false; }
                wasRunning = false;
                return;
            }
            wasRunning = true;
            if (position < 0.0) { lastStep = -1; return; }
            const int step = (int) std::floor (position + 1.0e-7);
            if (step != lastStep)
            {
                // a jump (a loop, a locate) drops what was still waiting to sound
                if (lastStep >= 0 && step != lastStep + 1) dropTaps();
                lastStep = step;
                schedule (step, 1.0 / stepRate);
            }
        }

        void dropTaps()
        {
            for (int q = 0; q < nQueue;)
                if (! queue[(size_t) q].omen) queue[(size_t) q] = queue[(size_t) --nQueue];
                else ++q;
        }

        void schedule (int g, double len)
        {
            const int omen = kOmenOf[std::clamp ((int) std::lround (prm[pOmen]), 0, 3)];
            const bool isOmen = omen > 0 && (g / 16) % omen == omen - 1;
            if (isOmen && g % 16 == 4) threeKnocks (now, (int) (len * 4.0));
            omenBar = isOmen;
            if (isOmen) return;
            const float swing = prm[pSwing] * 0.01f, stray = prm[pStray] * 0.01f, rot = prm[pRot] * 0.01f;
            const bool note = (int) std::lround (prm[pStart]) == startNote;
            for (int bi = 0; bi < kBeetles; ++bi)
            {
                const Beetle& b = nest.b[(size_t) bi];
                if (! b.on) continue;
                const int i = g % b.loop;
                Ring32 r;
                holes (bi, g / b.loop, r);
                const Hit& h = r[(size_t) i];
                if (! h.on) continue;
                double late = 0.0;
                if (g % 2 == 1) late += swing * 0.36 * len;
                late += hash (b.seed, g % (16 * std::max (1, nest.phrase)), 21) * stray * 0.45 * len;
                const double gap = len / h.gap;
                double t = 0.0;
                for (int k = 0; k < h.burst; ++k)
                {
                    float tune = b.tune + (h.answer ? 5.0f : 0.0f) + (note ? (float) (heldNote - 60) : 0.0f);
                    float vel = h.vel * (1.0f - 0.09f * (float) k) * (note ? heldVel : 1.0f), cut = 1.0f;
                    bool rev = false;
                    // Rot: some taps land wrong in soft wood.
                    if (rot > 0.0f && hash (b.seed, g, k, 31) < (double) rot * 0.45)
                    {
                        const double kind = hash (b.seed, g, k, 32);
                        if (kind < 0.3) rev = true;
                        else if (kind < 0.55) tune -= 12.0f;
                        else if (kind < 0.8) cut = 0.12f;
                        else vel = 0.0f;
                    }
                    if (vel > 0.02f) push ({ now + (long long) std::floor (late + t), bi, i, h.pick + k, b.food, vel, tune, cut, rev, false });
                    t += gap * std::pow (0.93, k);            // a flurry speeds up, like the real beetle
                }
            }
        }

        void start (const Event& e)
        {
            const Beetle& b = nest.b[(size_t) e.beetle];
            const float* data = nullptr;
            int len = 0;
            float gain = 1.0f;
            bool own = false;
            static constexpr float foodGain[kFoods] = { 0.72f, 1.55f, 1.8f, 2.3f, 1.9f, 1.3f, 1.2f };
            int food = e.food;
            if (food == fOwn)
            {
                const Slices& s = slices[(size_t) e.beetle];
                if (s.n > 0)
                {
                    const Slice& c = s.s[(size_t) (e.pick % s.n)];
                    data = mAudio.data() + (size_t) e.beetle * (size_t) cap + c.start;
                    len = c.len; gain = c.gain; own = true;
                }
                else food = fSawdust;               // nothing fed yet
            }
            if (data == nullptr)
            {
                const auto& f = foods[(size_t) food][(size_t) (e.pick % kVars)];
                data = f.data(); len = (int) f.size();
            }
            if (len < 4) return;

            // where this beetle sits: across the two speakers, or around the room
            static constexpr double seat[kBeetles] = { 0.0, -0.7, 0.8, 0.3 }, around[kBeetles] = { 0.0, -105.0, 105.0, 180.0 };
            const double spread = prm[pSpread] * 0.01;
            const double jitter = (hash (e.pick, e.beetle, 41) - 0.5) * 0.3;
            const double pan = std::clamp (seat[e.beetle] * spread + jitter * std::min (1.0, spread * 2.0), -1.0, 1.0);
            double gl, gr;
            const double a = (pan + 1.0) * sk::pi / 4.0;
            gl = std::cos (a); gr = std::sin (a);

            Voice* v = nullptr;
            for (auto& x : voices) { if (! x.on) { v = &x; break; } if (v == nullptr || x.born < v->born) v = &x; }
            const float g = e.vel * e.vel * (e.omen ? 1.0f : b.level) * foodGain[own ? fOwn : food] * gain;
            const double azimuth = (around[e.beetle] * std::min (1.0, spread * 2.0) + jitter * 40.0) * sk::pi / 180.0;
            spatial.place (v->pan, azimuth, 0.0, gl * g, gr * g);
            v->data = data; v->len = len; v->own = own;
            v->end = std::max (2, (int) std::floor (len * e.cut));
            v->pos = 0.0;
            v->rate = std::pow (2.0, (e.tune + (hash (e.pick, 42) - 0.5) * 0.5) / 12.0);
            v->rev = e.rev;
            v->born = now;
            v->on = true;

            if (e.omen && e.step < 0) ++knockCount;
            ++taps[(size_t) e.beetle];
            lastTap[(size_t) e.beetle] = e.step;
        }

        double sr = 48000.0, hostBpm = 120.0, hostPpq = 0.0, freeSteps = 0.0, position = 0.0, stepRate = 0.0;
        bool hostPlaying = false, wasRunning = false, omenBar = false;
        int held = 0, heldNote = 60, lastStep = -1;
        float heldVel = 1.0f, smHollow = 0.4f, smCrypt = 0.18f, smGain = 1.52f;
        long long now = 0;
        std::array<float, kNumParams> prm {};
        Nest nest;

        std::array<std::array<std::vector<float>, kVars>, fSigil + 1> foods;
        Saved saved, staged;
        std::atomic<bool> stagedReady { false };

        std::vector<float> mAudio, mMeta, envTmp;
        std::array<Slices, kBeetles> slices;
        int cap = 0, hop = 288;

        std::array<Event, kQueue> queue;
        int nQueue = 0;
        std::array<Voice, kVoices> voices;
        std::array<Res, 5> res;
        int nRes = 0, woodKey = -1;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan bedL, bedR;
        sk::Fdn8 fdn;
        XorShift noise { 4242u };
        std::array<unsigned, kBeetles> taps {};
        std::array<int, kBeetles> lastTap { -1, -1, -1, -1 };
        unsigned knockCount = 0;
    };
}
