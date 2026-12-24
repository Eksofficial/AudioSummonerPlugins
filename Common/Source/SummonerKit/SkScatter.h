#pragma once

// A random amount for a dial (plain C++, opt-in): every hit moves the dial by up to that share of its range, either way, for that hit only.
//
//   parameters: sk::scatter::amount ("hammerrnd", "Hammer random") for each dial, in the order of the dials, at the end of the enum
//   engine:     sk::scatter::Throw<10> t;   t.roll (v, first, seed)   at a hit: draws the offsets (the take's own seed, so takes repeat); false when every amount is 0
//               t.apply (w, kParams, dials)  moves the copied values w by them
//   window:     Node::scatter = the amount's parameter: a right-drag turns it, and a pale arc shows how far the dial may go (SkRite.h)
// Test: tests/scatter_test.cpp

#include <algorithm>
#include <cmath>
#include <cstdint>
#include "SkParams.h"

namespace sk { namespace scatter
{
    inline constexpr ParamInfo amount (const char* id, const char* name) { return { id, name, 0.0f, 100.0f, 1.0f, 0.0f, 0, "%", 0, nullptr, 0, 0.0f, false }; }

    // a value moved by `by` of its range, along the way the dial turns
    inline float moved (const ParamInfo& p, float value, double by)
    {
        if (by == 0.0 || ! (p.hi > p.lo)) return value;
        const double sk = p.kind == 0 && p.skewCentre > p.lo && p.skewCentre < p.hi ? std::log (0.5) / std::log ((double) (p.skewCentre - p.lo) / (double) (p.hi - p.lo)) : 1.0;
        double u = std::clamp ((double) (value - p.lo) / (double) (p.hi - p.lo), 0.0, 1.0); if (sk != 1.0) u = std::pow (u, sk);
        u = std::clamp (u + by, 0.0, 1.0); if (sk != 1.0) u = std::pow (u, 1.0 / sk);
        return (float) (p.lo + (p.hi - p.lo) * u);
    }
    inline double draw (std::uint32_t seed, int i) { std::uint32_t h = seed * 0x9E3779B1u + (std::uint32_t) (i + 1) * 0x85EBCA77u; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15; return (double) h / 2147483647.5 - 1.0; }

    template <int N> struct Throw
    {
        double off[N] {}; bool any = false;
        void clear() { any = false; for (auto& o : off) o = 0.0; }
        bool roll (const float* v, int first, std::uint32_t seed) { any = false; for (int i = 0; i < N; ++i) { const float a = v[first + i]; off[i] = a > 0.0f ? 0.005 * (double) a * draw (seed, i) : 0.0; any = any || a > 0.0f; } return any; }
        void apply (float* w, const ParamInfo* info, const int* dials) const { if (any) for (int i = 0; i < N; ++i) w[dials[i]] = moved (info[dials[i]], w[dials[i]], off[i]); }
    };
}}
