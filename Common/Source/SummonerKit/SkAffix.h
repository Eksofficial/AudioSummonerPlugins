#pragma once

// Affixes: the loot effects shared by Mimic and Bonecrawl. An item has up to
// four affixes (a type and an amount); the chain plays them in a fixed,
// musical order. Every range is curated so that any roll, even a Mythic or a
// curse, stays mixable.

#include "SkDsp.h"
#include <array>
#include <string>

namespace sk::affix
{
    enum Type
    {
        none = 0, echo, reverb, pitchUp, pitchDown, crush, drive, muffle, shimmer,
        chorus, tremolo, stutter, reverse, drown, wide, ring, kNumTypes
    };

    inline const char* const kTypeNames[kNumTypes] = { "None", "Echo", "Reverb", "Pitch Up", "Pitch Down", "Crush", "Drive", "Muffle", "Shimmer",
                                                       "Chorus", "Tremolo", "Stutter", "Reverse", "Drown", "Wide", "Ring" };
    // words for item names: a prefix and an "of ..." suffix per affix
    inline const char* const kPrefix[kNumTypes] = { "", "Echoing", "Cavernous", "Shrill", "Sunken", "Broken", "Burning", "Muffled", "Radiant",
                                                    "Doubled", "Trembling", "Stuttering", "Backward", "Drowned", "Vast", "Ringing" };
    inline const char* const kSuffix[kNumTypes] = { "", "of the Long Hall", "of the Cathedral", "of the Sparrow", "of the Deep", "of Static",
                                                    "of Embers", "of Wool", "of Starlight", "of Twins", "of Fear", "of Hiccups", "of Yesterday",
                                                    "of the Tide", "of the Horizon", "of Bells" };

    inline const char* const kRarities[] = { "Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic" };
    //==========================================================================
    class Chain
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& r : echoRing) r.init ((int) (2.2 * sr));
            for (auto& r : pitchRing) r.init ((int) (0.2 * sr));
            for (auto& r : chorusRing) r.init ((int) (0.05 * sr));
            for (auto& r : revRing) r.init ((int) (3.3 * sr));   // two beats at 40 BPM (the slowest the chain follows), plus room
            for (auto& r : drownRing) r.init ((int) (0.02 * sr));
            wideRing.init ((int) (0.03 * sr));
            for (auto& s : pitchSh) s.setWindow (0.05 * sr);
            for (auto& s : shimSh) s.setWindow (0.08 * sr);
            shimRing.init ((int) (0.2 * sr));
            verb.prepare (sr, 2.6, 4321u);
            verb.setDiffusion (0.6);
            reset();
        }

        void reset()
        {
            for (auto& r : echoRing) r.clear();
            for (auto& r : pitchRing) r.clear();
            for (auto& r : chorusRing) r.clear();
            for (auto& r : revRing) r.clear();
            for (auto& r : drownRing) r.clear();
            wideRing.clear(); shimRing.clear(); verb.reset();
            for (auto& l : muffleA) l.s = 0.0;
            for (auto& l : muffleB) l.s = 0.0;
            for (auto& l : drownLp) l.s = 0.0;
            for (auto& l : echoLp) l.s = 0.0;
            holdN = 0; heldL = heldR = 0.0; ringPh = 0.0; tremPh = 0.0; chorusPh = 0.0; drownPh = 0.0; revPos = 0;
        }

        // types / amounts: four slots (0..1 amounts). bpm for the synced ones.
        void set (const int* types, const float* amounts, double bpm, int count = 4)
        {
            amt.fill (0.0);
            for (int i = 0; i < count; ++i)
                if (types[i] > none && types[i] < kNumTypes) amt[(size_t) types[i]] = std::max (amt[(size_t) types[i]], (double) amounts[i]);
            beat = 60.0 / std::max (40.0, std::min (240.0, bpm)) * sr;

            static const int st[4] = { 3, 5, 7, 12 };
            const double up = amt[pitchUp], dn = amt[pitchDown];
            const double semis = up > 0.0 ? st[std::min (3, (int) (up * 3.99))] : (dn > 0.0 ? -st[std::min (3, (int) (dn * 3.99))] : 0.0);
            for (auto& s : pitchSh) s.setCents (semis * 100.0);
            pitchMix = std::max (up, dn) > 0.0 ? 0.55 + 0.45 * std::max (up, dn) : 0.0;

            echoD = (amt[echo] < 0.5 ? 0.5 : 0.75) * beat;
            echoFb = 0.2 + 0.45 * amt[echo];
            for (auto& l : echoLp) l.c = sk::lpCoef (4500.0, sr);
            verb.set (1.0 + 1.4 * std::max (amt[reverb], amt[shimmer]), 1.0 + 4.5 * std::max (amt[reverb], amt[shimmer] * 1.2), 6500.0, 0.6);
            for (auto& s : shimSh) s.setCents (1200.0);
            const double cut = 9000.0 * std::pow (0.07, amt[muffle]);
            for (auto& l : muffleA) l.c = sk::lpCoef (cut, sr);
            for (auto& l : muffleB) l.c = sk::lpCoef (cut, sr);
            for (auto& l : drownLp) l.c = sk::lpCoef (900.0 - 500.0 * amt[drown], sr);
            bits = amt[crush] > 0.0 ? std::pow (2.0, 12.0 - 8.0 * amt[crush]) : 0.0;
            holdLen = amt[crush] > 0.0 ? 1 + (int) (amt[crush] * 7.0) : 1;
            ringHz = 90.0 * std::pow (8.0, amt[ring]);
        }

        inline void process (double& l, double& r)
        {
            // pitch
            if (pitchMix > 0.0)
            {
                pitchRing[0].push (l); pitchRing[1].push (r);
                const double pl = pitchSh[0].process (pitchRing[0], 0.0) * 1.5, pr = pitchSh[1].process (pitchRing[1], 0.0) * 1.5;
                l += (pl - l) * pitchMix; r += (pr - r) * pitchMix;
            }
            // drive
            if (amt[drive] > 0.0)
            {
                const double k = 1.0 + 10.0 * amt[drive], n = 1.0 / std::tanh (std::min (3.0, k * 0.5));
                const double m = 0.4 + 0.6 * amt[drive], comp = std::pow (10.0, -8.0 * amt[drive] / 20.0);
                l += (std::tanh (l * k) * n * 0.5 - l) * m; r += (std::tanh (r * k) * n * 0.5 - r) * m;
                l *= comp; r *= comp;
            }
            // crush
            if (bits > 0.0)
            {
                if (++holdN >= holdLen) { holdN = 0; heldL = std::round (l * bits) / bits; heldR = std::round (r * bits) / bits; }
                const double m = 0.5 + 0.5 * amt[crush];
                l += (heldL - l) * m; r += (heldR - r) * m;
            }
            // muffle
            if (amt[muffle] > 0.0) { l = muffleB[0].process (muffleA[0].process (l)); r = muffleB[1].process (muffleA[1].process (r)); }
            // drown: under water, wobbling
            if (amt[drown] > 0.0)
            {
                drownPh += 0.8 / sr; if (drownPh >= 1.0) drownPh -= 1.0;
                const double d = 0.003 * sr * (1.0 + 0.7 * sk::sin01 (drownPh)) + 2.0;
                drownRing[0].push (l); drownRing[1].push (r);
                const double wl = drownLp[0].process (drownRing[0].read (d)), wr = drownLp[1].process (drownRing[1].read (d * 1.1));
                const double m = 0.5 + 0.5 * amt[drown];
                l += (wl * 1.3 - l) * m; r += (wr * 1.3 - r) * m;
            }
            // ring
            if (amt[ring] > 0.0)
            {
                ringPh += ringHz / sr; if (ringPh >= 1.0) ringPh -= 1.0;
                const double c = sk::sin01 (ringPh) * 1.4, m = 0.3 + 0.45 * amt[ring];
                l += (l * c - l) * m; r += (r * c - r) * m;
            }
            // chorus
            if (amt[chorus] > 0.0)
            {
                chorusPh += 0.6 / sr; if (chorusPh >= 1.0) chorusPh -= 1.0;
                chorusRing[0].push (l); chorusRing[1].push (r);
                const double dep = 0.004 * sr * amt[chorus];
                const double cl = chorusRing[0].read (0.012 * sr + dep * (1.0 + sk::sin01 (chorusPh)));
                const double cr = chorusRing[1].read (0.014 * sr + dep * (1.0 + sk::sin01 (chorusPh + 0.25)));
                l = l * 0.75 + cl * 0.55; r = r * 0.75 + cr * 0.55;
            }
            // tremolo and stutter (on the beat)
            pos += 1.0;
            if (amt[tremolo] > 0.0)
            {
                tremPh = std::fmod (pos / (beat * 0.25), 1.0);
                const double g = 1.0 - amt[tremolo] * 0.8 * (0.5 + 0.5 * sk::sin01 (tremPh));
                l *= g; r *= g;
            }
            if (amt[stutter] > 0.0)
            {
                const double step = beat * 0.25;
                const int s = (int) std::fmod (pos / step, 16.0);
                const double ph = std::fmod (pos, step) / step;
                static const bool pat[16] = { 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0 };
                const double duty = 1.0 - 0.55 * amt[stutter];
                double g = (pat[s] || amt[stutter] < 0.35) ? (ph < duty ? 1.0 : 0.0) : (1.0 - amt[stutter]);
                gateNow += (g - gateNow) * 0.02;
                l *= gateNow; r *= gateNow;
            }
            // reverse: the last beat, played backwards under you
            if (amt[reverse] > 0.0)
            {
                revRing[0].push (l); revRing[1].push (r);
                const double win = beat;
                const double ph = std::fmod (pos, win) / win;
                const double d = 2.0 * ph * win + 4.0;
                const double w = std::sin (sk::pi * ph);
                const double m = 0.35 + 0.4 * amt[reverse];
                l += revRing[0].read (d) * w * m; r += revRing[1].read (d) * w * m;
            }
            // echo (ping-pong)
            if (amt[echo] > 0.0)
            {
                const double el = echoLp[0].process (echoRing[1].read (echoD)), er = echoLp[1].process (echoRing[0].read (echoD));
                echoRing[0].push (l + el * echoFb);
                echoRing[1].push (r + er * echoFb);
                const double m = 0.25 + 0.35 * amt[echo];
                l += el * m; r += er * m;
            }
            // reverb and shimmer
            const double rv = std::max (amt[reverb], amt[shimmer]);
            if (rv > 0.0)
            {
                double in = (l + r) * 0.5;
                if (amt[shimmer] > 0.0)
                {
                    shimRing.push (shimFb);
                    in += shimSh[0].process (shimRing, 0.0) * 0.6 * amt[shimmer];
                }
                double vl, vr;
                verb.process (in, vl, vr);
                shimFb = (vl + vr) * 0.5;
                const double m = 0.18 + 0.4 * rv;
                l += vl * m; r += vr * m;
            }
            // wide
            if (amt[wide] > 0.0)
            {
                wideRing.push (r);
                const double hr = wideRing.read (0.004 * sr + 0.012 * sr * amt[wide]);
                const double mid = (l + r) * 0.5, side = (l - r) * 0.5 * (1.0 + 1.2 * amt[wide]);
                l = mid + side; r = (mid - side) * (1.0 - 0.5 * amt[wide]) + hr * 0.5 * amt[wide];
            }
        }

    private:
        double sr = 48000.0, beat = 24000.0, pos = 0.0;
        std::array<double, kNumTypes> amt {};
        std::array<sk::Ring, 2> echoRing, pitchRing, chorusRing, revRing, drownRing;
        sk::Ring wideRing, shimRing;
        std::array<sk::Shifter, 2> pitchSh, shimSh;
        std::array<sk::Lp1, 2> muffleA, muffleB, drownLp, echoLp;
        sk::Fdn8 verb;
        double pitchMix = 0, echoD = 12000, echoFb = 0.3, bits = 0, heldL = 0, heldR = 0, ringPh = 0, ringHz = 200, tremPh = 0, chorusPh = 0;
        double drownPh = 0, gateNow = 1, shimFb = 0;
        int holdN = 0, holdLen = 1, revPos = 0;
    };

}
