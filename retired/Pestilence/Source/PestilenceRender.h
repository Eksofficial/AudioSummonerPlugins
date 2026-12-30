#pragma once

// Pestilence: offline renders for game export (plain C++, no JUCE; the window runs them on a background thread).
//  - renderLoop: the current settings as a seamless loop. The swarm is warmed up first (so the loop is the swarm as
//    it settles, not its arrival), then Length plus a crossfade is rendered and the crossfade's tail is laid over
//    the head with an equal-power fade, so the last sample runs straight on into the first.
//  - the Agitation ladder: the same loop (same seed, same length) at five Agitation steps, 0 25 50 75 100.
//  - renderAction: one variation of a one-shot action (Scatter, Pass, Gather, Burst), starting from silence or the
//    settled swarm and ending in silence.
// Names: Pestilence_<Kind>_Loop.wav, Pestilence_<Kind>_Loop_Agit3.wav, Pestilence_<Kind>_Scatter_01.wav.

#include <atomic>
#include <memory>
#include <string>
#include <vector>
#include "PestilenceDsp.h"

namespace pst
{
    struct Clip { std::vector<float> L, R; };

    inline const double kLadder[5] = { 0.0, 0.25, 0.5, 0.75, 1.0 };

    // runs the engine and keeps the first two channels (stereo or binaural)
    inline bool renderRaw (Engine& e, long frames, Clip* out, const std::atomic<bool>* cancel)
    {
        if (out) { out->L.resize ((size_t) frames); out->R.resize ((size_t) frames); }
        for (long i = 0; i < frames; i += kBlk)
        {
            if (cancel && (i & 8191) == 0 && cancel->load()) return false;
            e.block (kBlk);
            if (out)
                for (int j = 0; j < kBlk && i + j < frames; ++j) { out->L[(size_t) (i + j)] = (float) e.outBlk[j][0]; out->R[(size_t) (i + j)] = (float) e.outBlk[j][1]; }
        }
        return true;
    }

    inline std::unique_ptr<Engine> offlineEngine (const float* v, double sr, sk::OutMode mode)
    {
        auto e = std::make_unique<Engine>();
        e->s = settingsFrom (v);
        e->prepare (sr);
        e->setOutput (mode, 0.0);
        e->reset();
        e->gateOpen = true; e->gate = 1.0;
        return e;
    }

    inline double crossfadeSeconds (double seconds) { return clampv (seconds * 0.2, 0.5, 2.0); }

    // agit < 0: as the parameters set it
    inline bool renderLoop (const float* v, double sr, double seconds, double agit, sk::OutMode mode, Clip& out, const std::atomic<bool>* cancel = nullptr)
    {
        auto e = offlineEngine (v, sr, mode);
        if (agit >= 0.0) { e->s.agit = agit; e->agS = e->agE = agit; }
        const double warm = e->s.behav == bApproach ? 14.0 : (e->s.behav == bPass ? 8.0 : 5.0);
        if (! renderRaw (*e, (long) (warm * sr), nullptr, cancel)) return false;
        const long N = (long) std::lround (seconds * sr), X = (long) std::lround (crossfadeSeconds (seconds) * sr);
        Clip raw;
        if (! renderRaw (*e, N + X, &raw, cancel)) return false;
        out.L.assign (raw.L.begin(), raw.L.begin() + N); out.R.assign (raw.R.begin(), raw.R.begin() + N);
        for (long i = 0; i < X; ++i)
        {
            const double t = (i + 0.5) / (double) X, wi = std::sin (0.5 * kPi * t), wo = std::cos (0.5 * kPi * t);
            out.L[(size_t) i] = (float) (raw.L[(size_t) i] * wi + raw.L[(size_t) (N + i)] * wo);
            out.R[(size_t) i] = (float) (raw.R[(size_t) i] * wi + raw.R[(size_t) (N + i)] * wo);
        }
        return true;
    }

    inline double actionSeconds (int type, const Engine& e)
    {
        switch (type)
        {
            case aScatter: return 4.0;
            case aPass:    return e.aDur + 1.5;
            case aGather:  return 5.0;
            default:       return 5.0;
        }
    }

    inline std::uint32_t variationSeed (int seed, int k) { return (std::uint32_t) (seed * 92821 + k * 68917 + 12345) | 1u; }

    inline bool renderAction (const float* v, double sr, int type, int k, sk::OutMode mode, Clip& out, const std::atomic<bool>* cancel = nullptr)
    {
        std::vector<float> pv (v, v + kNumParams);
        pv[pSeed] = (float) ((((int) v[pSeed] - 1 + k * 37) % 9999) + 1);
        auto e = offlineEngine (pv.data(), sr, mode);
        e->oneShot = true;
        const std::uint32_t vs = variationSeed ((int) v[pSeed], k);
        if (type == aScatter)
        {
            if (! renderRaw (*e, (long) (2.5 * sr), nullptr, cancel)) return false;   // the swarm settles first
        }
        else if (type == aPass || type == aBurst)
        {
            for (auto& a : e->ag) { a.state = 0; a.alive = a.aliveT = 0.0; }        // nobody is there yet
        }
        else if (type == aGather)
        {
            for (auto& a : e->ag) if (a.state == 1) e->place (a, 3);                // they start far out
        }
        e->fire (type, 1.0, vs);
        const double secs = actionSeconds (type, *e);
        Clip raw;
        if (! renderRaw (*e, (long) (secs * sr), &raw, cancel)) return false;
        const long N = (long) raw.L.size(), fi = (long) (0.01 * sr), fo = std::min (N / 3, (long) (0.8 * sr));
        for (long i = 0; i < fi && i < N; ++i) { const float g = (float) i / (float) fi; raw.L[(size_t) i] *= g; raw.R[(size_t) i] *= g; }
        for (long i = 0; i < fo; ++i) { const double g = 0.5 + 0.5 * std::cos (kPi * (i + 1) / (double) fo); raw.L[(size_t) (N - fo + i)] *= (float) g; raw.R[(size_t) (N - fo + i)] *= (float) g; }
        out = std::move (raw);
        return true;
    }

    // "Rats", or "Rats-Flies" when both kinds are heard
    inline std::string kindTag (const float* v)
    {
        const int a = clampv ((int) std::lround (v[pKindA]), 0, kNumKinds - 1), b = clampv ((int) std::lround (v[pKindB]), 0, kNumKinds - 1);
        const float bl = v[pBlend];
        if (bl <= 0.0f || a == b) return kindNames()[a];
        if (bl >= 100.0f) return kindNames()[b];
        return std::string (kindNames()[a]) + "-" + kindNames()[b];
    }
    inline std::string loopName (const float* v, int step) { return "Pestilence_" + kindTag (v) + "_Loop" + (step > 0 ? "_Agit" + std::to_string (step) : std::string()) + ".wav"; }
    inline std::string actionName (const float* v, int type, int k)
    {
        const char* nm[kNumActions] = { "Scatter", "Pass", "Gather", "Burst" };
        const int n = k + 1;
        return "Pestilence_" + kindTag (v) + "_" + nm[clampv (type, 0, kNumActions - 1)] + "_" + (n < 10 ? "0" : "") + std::to_string (n) + ".wav";
    }
}
