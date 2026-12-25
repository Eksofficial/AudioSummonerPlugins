#pragma once
// The stones that jump along the row (plain C++). A stone lands, strikes with the speed it has, keeps part of it and is thrown on to the next stake.
// With Snap only the throw changes, so that it comes down on the grid: how hard it lands is always its own.
#include "PalisadeStake.h"

namespace pal
{
    enum Path { along = 0, backAndForth, wandering, oneStake, skipping, kNumPaths };
    struct StoneSet { int count = 1, path = along; double bounce = 0.6, pace = 0.42, grid = 0; };     // pace: seconds in the air at full speed. grid: quarter notes, 0 is free

    struct Stone { bool on = false; int from = 0, to = 0, dir = 1, hops = 0; double v = 0, left = 0, total = 1, high = 0; };

    class Stones
    {
    public:
        static constexpr int kMost = 3, kStakes = 8;
        std::array<Stone, kMost> stone;
        void clear() { for (auto& s : stone) s.on = false; }
        bool flying() const { for (const auto& s : stone) if (s.on) return true; return false; }

        // all of them are thrown together: the first lands at once, the others are already on their way
        template <class Land> void drop (int stake, double v, std::uint32_t take, const StoneSet& set, double beat, double beatsPerSec, bool host, Land&& land)
        {
            clear(); dice.seed (take, 91); anchor = host ? 0.0 : beat;
            for (int i = 0; i < std::clamp (set.count, 0, kMost); ++i)
            {
                auto& s = stone[(size_t) i]; s = {}; s.on = true; s.v = std::clamp (v, 0.05, 1.0) * (1.0 - 0.17 * i); s.to = std::clamp (stake, 0, kStakes - 1); s.dir = i == 1 ? -1 : 1;
                if (i == 0) arrive (s, set, beat, beatsPerSec, land); else { s.from = s.to; next (s, set); fly (s, set, beat, beatsPerSec, 0.45 + 0.2 * i); }
            }
        }
        template <class Land> void tick (const StoneSet& set, double beat, double beatsPerSec, double dt, Land&& land)
        {
            for (auto& s : stone) if (s.on) { s.left -= dt * (set.grid > 0 ? beatsPerSec : 1.0); if (s.left <= 1.0e-9) arrive (s, set, beat, beatsPerSec, land); }
        }
        void shake (double by) { for (auto& s : stone) if (s.on) s.v = std::min (1.0, s.v + 0.5 * by); }
        double keeps[kStakes] { 1, 1, 1, 1, 1, 1, 1, 1 };        // how much each stake gives back

    private:
        template <class Land> void arrive (Stone& s, const StoneSet& set, double beat, double beatsPerSec, Land& land)
        {
            land (s.to, s.v); const bool forever = set.bounce > 0.995; if (! forever) s.v *= (0.62 + 0.36 * set.bounce) * (1.0 - (1.0 - keeps[s.to]) * (1.0 - set.bounce));
            s.from = s.to; ++s.hops; const double rests = set.grid > 0 ? 0.5 * set.grid / beatsPerSec : 0.012; if (! forever && (s.v < 0.05 || s.v * set.pace < rests)) { s.on = false; return; }
            next (s, set); fly (s, set, beat, beatsPerSec, 1.0);
        }
        void next (Stone& s, const StoneSet& set)
        {
            switch (set.path)
            {
                case along: s.to = (s.from + s.dir + kStakes) % kStakes; break;
                case backAndForth: if (s.from + s.dir < 0 || s.from + s.dir >= kStakes) s.dir = -s.dir; s.to = s.from + s.dir; break;
                case wandering: { int d = dice.u() < 0.5 ? -1 : 1; if (dice.u() < 0.3) d *= 2; if (s.from + d < 0 || s.from + d >= kStakes) d = -d; s.to = std::clamp (s.from + d, 0, kStakes - 1); break; }
                case skipping: s.to = (s.from + 3 * s.dir + kStakes) % kStakes; break;
                default: s.to = s.from; break;
            }
        }
        void fly (Stone& s, const StoneSet& set, double beat, double beatsPerSec, double part)
        {
            const double t = std::max (0.004, set.pace * s.v * part); double secs = t;
            if (set.grid > 0)
            {
                const double at = (beat - anchor) / set.grid, whole = std::floor (at + 0.5); const double n = std::max (1.0, std::floor (t * beatsPerSec / set.grid + 0.5));
                s.left = std::max (1.0e-6, (whole + n - at) * set.grid); secs = s.left / beatsPerSec;
            }
            else s.left = t + s.left * (s.left > -0.01 && s.left < 0 ? 1.0 : 0.0);          // (what it was late by is taken off, so the time between landings is exact)
            s.total = s.left; s.high = secs;
        }
        Rng dice; double anchor = 0;
    };
}
