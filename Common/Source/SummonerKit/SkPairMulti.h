#pragma once
// SkPairMulti.h: makes a stereo engine work on a 5.1 or 7.1 track, the way Vessel 2.2.0 and Reckoner do.
//
//   using Dsp = sk::PairMulti<myns::Dsp>;      // in the plugin's Traits
//
// One engine per channel pair in kit order: (L R) (C) (LFE) (Ls Rs) (Lsr Rsr). Every engine gets the same parameters,
// transport and events; each analyses and processes its own pair. Mono and stereo run engine 0 alone and are bit for bit
// what the bare engine gave (a mono slot is fed L = R and writes only its left output). The window, the meters and
// the Link signals come from engine 0, the front pair.
//
// Option: kLfePass = true passes the LFE through untouched (delayed by the engine's latency) instead of running an engine on it
// (a pitch shifter has nothing to do on a sub channel). Seeds: regenerate (seed) gives pair p the seed seedFor (seed, p), pair 0 the
// seed itself, so the pairs do not make the same random choices.
//
// The engine must have prepare, reset, setParams, regenerate, setOutput, command, process (double, double, double*), getLatencySamples
// and fillView, as the kit asks; setTransport, event, maxLatencySamples, linkSignal and linkSignalName are passed on when it has them.
// Surround setOutput modes are not passed on: every pair runs in stereo (binaural stays on for pair 0 on a stereo output).

#include "SkSpatial.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <type_traits>
#include <utility>
#include <vector>

namespace sk
{
    template <class D, bool kLfePass = false>
    class PairMulti
    {
    public:
        using View = typename D::View;
        static constexpr bool kMonoAsStereo = true;   // (SkProcessor.h) one input channel: the front pair's engine writes both sides, not only the left
        static constexpr int kPairs = 5;   // (L R) (C) (LFE) (Ls Rs) (Lsr Rsr)

        static unsigned int seedFor (unsigned int seed, int pair) { return seed ^ (0x9E3779B9u * (unsigned int) pair); }

        void prepare (double sr)
        {
            for (auto& e : eng) e.prepare (sr);
            if constexpr (kLfePass)
            {
                lfeBuf.assign ((size_t) (eng[0].maxLatencySamples() + 8), 0.0);
                lfeWp = 0;
            }
        }
        void reset() { for (auto& e : eng) e.reset(); if constexpr (kLfePass) { std::fill (lfeBuf.begin(), lfeBuf.end(), 0.0); lfeWp = 0; } }
        void setParams (const float* v) { for (auto& e : eng) e.setParams (v); }
        void regenerate (unsigned int seed) { for (int p = 0; p < kPairs; ++p) eng[(size_t) p].regenerate (seedFor (seed, p)); }
        void setOutput (OutMode m, double lfe)
        {
            const bool surr = m == OutMode::surround51 || m == OutMode::surround71;
            eng[0].setOutput (surr ? OutMode::stereo : m, lfe);
            for (int p = 1; p < kPairs; ++p) eng[(size_t) p].setOutput (OutMode::stereo, lfe);
        }
        void command (int c) { for (auto& e : eng) e.command (c); }
        int getLatencySamples() const { return eng[0].getLatencySamples(); }
        void fillView (View& v) const { eng[0].fillView (v); }

        template <class X = D>
        auto setTransport (double bpm, double ppq, bool playing) -> decltype (std::declval<X&>().setTransport (bpm, ppq, playing), void())
        { for (auto& e : eng) e.setTransport (bpm, ppq, playing); }

        template <class X = D>
        auto event (int type, float a, float b, float c) -> decltype (std::declval<X&>().event (type, a, b, c), void())
        { for (auto& e : eng) e.event (type, a, b, c); }

        template <class X = D>
        auto maxLatencySamples() const -> decltype (std::declval<const X&>().maxLatencySamples())
        { return eng[0].maxLatencySamples(); }

        template <class X = D>
        static auto linkSignalName (int k) -> decltype (X::linkSignalName (k)) { return X::linkSignalName (k); }
        template <class X = D>
        auto linkSignal (int k) const -> decltype (float (std::declval<const X&>().linkSignal (k)))
        { return eng[0].linkSignal (k); }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            const int pairs = n >= 8 ? 5 : (n >= 6 ? 4 : 1);
            static const int a[kPairs] = { 0, 2, 3, 4, 6 }, b[kPairs] = { 1, -1, -1, 5, 7 };
            double o[8] = {};
            for (int p = 0; p < pairs; ++p)
            {
                const double l = in[a[p]], r = (n >= 2 && b[p] >= 0) ? in[b[p]] : l;
                if constexpr (kLfePass) if (p == 2)
                {
                    // the LFE goes round the engines, as late as they are
                    lfeBuf[(size_t) lfeWp] = l;
                    const int lat = std::min (eng[0].getLatencySamples(), (int) lfeBuf.size() - 1);
                    int rp = lfeWp - lat; if (rp < 0) rp += (int) lfeBuf.size();
                    o[a[p]] = lfeBuf[(size_t) rp];
                    if (++lfeWp >= (int) lfeBuf.size()) lfeWp = 0;
                    continue;
                }
                double ev[MaxOut];
                eng[(size_t) p].process (l, r, ev);
                o[a[p]] = ev[0];
                if (b[p] >= 0 && n >= 2) o[b[p]] = ev[1];
            }
            for (int k = 0; k < 8; ++k) out[k] = k < n ? o[k] : 0.0;
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        D& engine (int p) { return eng[(size_t) p]; }   // for tests
        const D& engine (int p) const { return eng[(size_t) p]; }   // for a window that reads something of the engine's (Aether's Listen)

    private:
        std::array<D, kPairs> eng;
        std::vector<double> lfeBuf;
        int lfeWp = 0;
    };
}
