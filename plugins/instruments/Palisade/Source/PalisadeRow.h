#pragma once
// Eight stakes in one rail (plain C++). A little of what each one does goes through the rail to the others, and those whose notes agree hum along.
#include "PalisadeStake.h"

namespace pal
{
    class Row
    {
    public:
        static constexpr int kStakes = 8, kStep = Stake::kStep;
        void prepare (double sr) { for (auto& s : stake) s.prepare (sr); clear(); }
        void reset() { for (auto& s : stake) s.reset(); clear(); }
        void setRail (double x) { rail = 0.2 * std::clamp (x, 0.0, 1.0); }      // (at half its size when notes agree: seven stakes on one note give back less than they get, so it can only die away)
        Stake& operator[] (int i) { return stake[(size_t) std::clamp (i, 0, kStakes - 1)]; }

        // one buffer for each stake. The rail answers one step late, so blocks of any size give the same
        void render (float* const* y, int n)
        {
            for (int at = 0; at < n;)
            {
                if (k == 0)
                {
                    double top = 0; for (int t = 0; t < kStep; ++t) { float a = 0; for (int s = 0; s < kStakes; ++s) a += now[s][t]; for (int s = 0; s < kStakes; ++s) heard[s][t] = (float) rail * (a - now[s][t]); top = std::max (top, (double) std::abs (a)); }
                    loud = rail > 0 && top > 1.0e-2;
                }
                const int c = std::min (n - at, kStep - k);
                for (int s = 0; s < kStakes; ++s) { stake[(size_t) s].render (y[s] + at, loud ? heard[s] + k : nullptr, c); for (int t = 0; t < c; ++t) now[s][k + t] = y[s][at + t]; }
                k = (k + c) % kStep; at += c;
            }
            for (int s = 0; s < kStakes; ++s) for (int t = 0; t < n; ++t) y[s][t] *= (float) Stake::kLevel;
        }

    private:
        void clear() { k = 0; loud = false; for (auto& a : now) for (auto& x : a) x = 0; for (auto& a : heard) for (auto& x : a) x = 0; }
        std::array<Stake, kStakes> stake; float now[kStakes][kStep] {}, heard[kStakes][kStep] {}; double rail = 0; int k = 0; bool loud = false;
    };
}
