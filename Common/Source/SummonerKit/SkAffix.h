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
    // A level that moves to its new value over a moment (a straight line); the first value is taken at once.
    struct Glide
    {
        double now = 0.0, target = 0.0, inc = 0.0; int left = 0; bool fresh = true;
        void to (double t, int samples)
        {
            if (fresh) { fresh = false; now = target = t; left = 0; return; }
            if (t == target) return;
            target = t; left = std::max (1, samples); inc = (target - now) / left;
        }
        inline double next() { if (left > 0) now = --left == 0 ? target : now + inc; return now; }
    };

    // Nothing in the chain switches: an effect that comes on or goes off fades over 20 ms, its amount glides, a new echo time
    // or tempo crossfades, and a new reverb size starts a second reverb while the first rings out. Every delay always hears the
    // track, so an effect that comes on never plays what it heard the last time it was on.
    class Chain
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            fade = std::max (1, (int) (0.02 * sr));
            for (auto& r : echoRing) r.init ((int) (2.2 * sr));
            for (auto& r : pitchRing) r.init ((int) (0.2 * sr));
            for (auto& r : chorusRing) r.init ((int) (0.05 * sr));
            for (auto& r : revRing) r.init ((int) (3.3 * sr));   // two beats at 40 BPM (the slowest the chain follows), plus room
            for (auto& r : drownRing) r.init ((int) (0.02 * sr));
            wideRing.init ((int) (0.03 * sr));
            for (auto& s : pitchSh) s.setWindow (0.05 * sr);
            for (auto& s : shimSh) { s.setWindow (0.08 * sr); s.setCents (1200.0); }
            shimRing.init ((int) (0.2 * sr));
            for (auto& v : verbs) { v.prepare (sr, 2.6, 4321u); v.setDiffusion (0.6); }
            for (auto& l : echoLp) l.c = sk::lpCoef (4500.0, sr);
            reset();
        }

        void reset()
        {
            for (auto& r : echoRing) r.clear();
            for (auto& r : pitchRing) r.clear();
            for (auto& r : chorusRing) r.clear();
            for (auto& r : revRing) r.clear();
            for (auto& r : drownRing) r.clear();
            wideRing.clear(); shimRing.clear();
            for (auto& v : verbs) v.reset();
            for (auto& l : muffleA) l.s = 0.0;
            for (auto& l : muffleB) l.s = 0.0;
            for (auto& l : drownLp) l.s = 0.0;
            for (auto& l : echoLp) l.s = 0.0;
            holdN = 0; heldL = heldR = 0.0; ringPh = 0.0; chorusPh = 0.0; drownPh = 0.0; shimFb = 0.0; gateNow = 1.0;
            pb = 0.0; oldX = echoX = 0.0; oldVerbG = oldVerbLv = 0.0; oldVerbOut = false; verbWait = 0;
            fresh = true;   // the next set() is taken at once
        }

        // The song position (beats), once a block: the beat effects start on the bar, so a passage sounds the same every time.
        void setSongPosition (double beats, bool playing)
        {
            if (! playing || ! std::isfinite (beats)) return;
            if (fresh) { pb = beats; return; }
            if (oldX > 0.0 || std::abs (beats - pb) < 0.005) return;
            oldOff = pb - beats; oldWin = beat; oldX = 1.0;
            pb = beats;
        }

        // types / amounts: four slots (0..1 amounts). bpm for the synced ones.
        void set (const int* types, const float* amounts, double bpm, int count = 4)
        {
            std::array<double, kNumTypes> amt {};
            for (int i = 0; i < count; ++i)
                if (types[i] > none && types[i] < kNumTypes) amt[(size_t) types[i]] = std::max (amt[(size_t) types[i]], (double) amounts[i]);

            static const int st[4] = { 3, 5, 7, 12 };
            const double up = amt[pitchUp], dn = amt[pitchDown], rvb = amt[reverb], shm = amt[shimmer];
            if (up > 0.0 || dn > 0.0)
                for (auto& s : pitchSh) s.setCents ((up > 0.0 ? st[std::min (3, (int) (up * 3.99))] : -st[std::min (3, (int) (dn * 3.99))]) * 100.0);
            amt[pitchUp] = std::max (up, dn); amt[pitchDown] = 0.0;   // one pitch effect: how much of it (the steps are set above)
            amt[reverb] = std::max (rvb, shm);                        // one reverb; the shimmer is what feeds back into it

            beatT = 60.0 / std::max (40.0, std::min (240.0, bpm)) * sr;
            if (fresh) beat = beatT;
            if (amt[echo] > 0.0) echoT = amt[echo] < 0.5 ? 0.5 : 0.75;
            if (fresh || (on[echo] == 0.0 && echoX <= 0.0)) echoD = echoT * beatT;

            for (size_t t = 1; t < kNumTypes; ++t)
            {
                const double a = amt[t];
                if (fresh) { a_[t] = Glide(); a_[t].to (a, 1); on[t] = a > 0.0 ? 1.0 : 0.0; }
                else if (a > 0.0 && on[t] == 0.0) { a_[t].fresh = true; a_[t].to (a, 1); }
                else if (a > 0.0) a_[t].to (a, fade);
                onT[t] = a > 0.0 ? 1.0 : 0.0;   // (going off: the amount stays and the effect fades)
            }
            if (amt[reverb] > 0.0)
            {
                const double size = 1.0 + 1.4 * amt[reverb], rt = 1.0 + 4.5 * std::max (rvb, shm * 1.2);
                if (size != vSize || rt != vRt) verbWait = (int) (0.05 * sr);   // a moving dial: one change, when it has stopped
                vSize = size; vRt = rt;
                if (fresh || on[reverb] == 0.0) { verbs[(size_t) vi].set (vSize, vRt, 6500.0, 0.6); verbWait = 0; }
            }
            fresh = false; moving = true; tick = 0;
            coefs();
        }

        inline void process (double& l, double& r)
        {
            if (moving) glide();
            // pitch
            pitchRing[0].push (l); pitchRing[1].push (r);
            if (on[pitchUp] > 0.0)
            {
                const double m = (0.55 + 0.45 * a_[pitchUp].now) * on[pitchUp];
                const double pl = pitchSh[0].process (pitchRing[0], 0.0) * 1.5, pr = pitchSh[1].process (pitchRing[1], 0.0) * 1.5;
                l += (pl - l) * m; r += (pr - r) * m;
            }
            // drive
            if (on[drive] > 0.0)
            {
                const double a = a_[drive].now, k = 1.0 + 10.0 * a, n = 1.0 / std::tanh (std::min (3.0, k * 0.5));
                const double m = (0.4 + 0.6 * a) * on[drive], comp = 1.0 + (std::pow (10.0, -8.0 * a / 20.0) - 1.0) * on[drive];
                l += (std::tanh (l * k) * n * 0.5 - l) * m; r += (std::tanh (r * k) * n * 0.5 - r) * m;
                l *= comp; r *= comp;
            }
            // crush
            if (on[crush] > 0.0)
            {
                if (++holdN >= holdLen) { holdN = 0; heldL = std::round (l * bits) / bits; heldR = std::round (r * bits) / bits; }
                const double m = (0.5 + 0.5 * a_[crush].now) * on[crush];
                l += (heldL - l) * m; r += (heldR - r) * m;
            }
            // muffle
            if (on[muffle] > 0.0)
            {
                const double ml = muffleB[0].process (muffleA[0].process (l)), mr = muffleB[1].process (muffleA[1].process (r));
                l = on[muffle] >= 1.0 ? ml : l + (ml - l) * on[muffle]; r = on[muffle] >= 1.0 ? mr : r + (mr - r) * on[muffle];
            }
            // drown: under water, wobbling
            drownRing[0].push (l); drownRing[1].push (r);
            if (on[drown] > 0.0)
            {
                drownPh += 0.8 / sr; if (drownPh >= 1.0) drownPh -= 1.0;
                const double d = 0.003 * sr * (1.0 + 0.7 * sk::sin01 (drownPh)) + 2.0;
                const double wl = drownLp[0].process (drownRing[0].read (d)), wr = drownLp[1].process (drownRing[1].read (d * 1.1));
                const double m = (0.5 + 0.5 * a_[drown].now) * on[drown];
                l += (wl * 1.3 - l) * m; r += (wr * 1.3 - r) * m;
            }
            // ring
            if (on[ring] > 0.0)
            {
                ringPh += ringHz / sr; if (ringPh >= 1.0) ringPh -= 1.0;
                const double c = sk::sin01 (ringPh) * 1.4, m = (0.3 + 0.45 * a_[ring].now) * on[ring];
                l += (l * c - l) * m; r += (r * c - r) * m;
            }
            // chorus
            chorusRing[0].push (l); chorusRing[1].push (r);
            if (on[chorus] > 0.0)
            {
                chorusPh += 0.6 / sr; if (chorusPh >= 1.0) chorusPh -= 1.0;
                const double dep = 0.004 * sr * a_[chorus].now, dry = 1.0 - 0.25 * on[chorus], m = 0.55 * on[chorus];
                const double cl = chorusRing[0].read (0.012 * sr + dep * (1.0 + sk::sin01 (chorusPh)));
                const double cr = chorusRing[1].read (0.014 * sr + dep * (1.0 + sk::sin01 (chorusPh + 0.25)));
                l = l * dry + cl * m; r = r * dry + cr * m;
            }
            // tremolo and stutter (on the beat). After a jump of the song or a new tempo, the old place in the beat fades into the new one.
            pb += 1.0 / beat;
            if (oldX > 0.0) oldX = std::max (0.0, oldX - 1.0 / fade);
            else if (beat != beatT) { oldOff = 0.0; oldWin = beat; oldX = 1.0; beat = beatT; }
            if (on[tremolo] > 0.0)
            {
                auto gain = [&] (double q) { q *= 4.0; return 1.0 - a_[tremolo].now * 0.8 * (0.5 + 0.5 * sk::sin01 (q - std::floor (q))); };
                double g = gain (pb);
                if (oldX > 0.0) g += (gain (pb + oldOff) - g) * oldX;
                g = 1.0 + (g - 1.0) * on[tremolo];
                l *= g; r *= g;
            }
            if (on[stutter] > 0.0)
            {
                const double a = a_[stutter].now, q = pb * 4.0 + 1.0e-9, f = std::floor (q), ph = q - f;
                const int s = (int) (f - 16.0 * std::floor (f / 16.0));
                static const bool pat[16] = { 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0 };
                const double duty = 1.0 - 0.55 * a;
                double g = (pat[s & 15] || a < 0.35) ? (ph < duty ? 1.0 : 0.0) : (1.0 - a);
                gateNow += (g - gateNow) * 0.02;
                g = 1.0 + (gateNow - 1.0) * on[stutter];
                l *= g; r *= g;
            }
            // reverse: the last beat, played backwards under you
            revRing[0].push (l); revRing[1].push (r);
            if (on[reverse] > 0.0)
            {
                const double m = (0.35 + 0.4 * a_[reverse].now) * on[reverse];
                auto back = [&] (double q, double win, double k)
                {
                    const double ph = q - std::floor (q), d = 2.0 * ph * win + 4.0, w = std::sin (sk::pi * ph) * m * k;
                    l += revRing[0].read (d) * w; r += revRing[1].read (d) * w;
                };
                if (oldX > 0.0) back (pb + oldOff, oldWin, oldX);
                back (pb, beat, 1.0 - oldX);
            }
            // echo (ping-pong)
            {
                double el = 0.0, er = 0.0;
                if (on[echo] > 0.0 || echoX > 0.0)
                {
                    if (echoX > 0.0) echoX = std::max (0.0, echoX - 1.0 / fade);
                    else if (echoD != echoT * beatT) { echoOld = echoD; echoD = echoT * beatT; echoX = 1.0; }
                    el = echoRing[1].read (echoD); er = echoRing[0].read (echoD);
                    if (echoX > 0.0) { el += (echoRing[1].read (echoOld) - el) * echoX; er += (echoRing[0].read (echoOld) - er) * echoX; }
                    el = echoLp[0].process (el) * on[echo]; er = echoLp[1].process (er) * on[echo];
                }
                const double a = a_[echo].now, fb = 0.2 + 0.45 * a, m = 0.25 + 0.35 * a;
                echoRing[0].push (l + el * fb);
                echoRing[1].push (r + er * fb);
                l += el * m; r += er * m;
            }
            // reverb and shimmer
            if (on[reverb] > 0.0)
            {
                double in = (l + r) * 0.5;
                shimRing.push (shimFb);
                if (on[shimmer] > 0.0) in += shimSh[0].process (shimRing, 0.0) * 0.6 * a_[shimmer].now * on[shimmer];
                double vl, vr;
                verbs[(size_t) vi].process (in * on[reverb], vl, vr);
                if (oldVerbG > 0.0)
                {
                    double ol, orr;
                    verbs[(size_t) (1 - vi)].process (0.0, ol, orr);
                    vl += ol * oldVerbG; vr += orr * oldVerbG;
                    oldVerbLv = std::max (oldVerbLv * 0.9999, std::abs (ol) + std::abs (orr));
                    if (oldVerbOut) oldVerbG -= 1.0 / fade;
                    if (oldVerbLv < 1.0e-5) oldVerbG = 0.0;
                }
                if (verbWait > 0 && --verbWait == 0) { if (oldVerbG > 0.0) { oldVerbOut = true; verbWait = fade + 2; } else swapVerb(); }
                shimFb = (vl + vr) * 0.5;
                const double m = (0.18 + 0.4 * a_[reverb].now) * on[reverb];
                l += vl * m; r += vr * m;
            }
            // wide
            wideRing.push (r);
            if (on[wide] > 0.0)
            {
                const double a = a_[wide].now * on[wide];
                const double hr = wideRing.read (0.004 * sr + 0.012 * sr * a_[wide].now);
                const double mid = (l + r) * 0.5, side = (l - r) * 0.5 * (1.0 + 1.2 * a);
                l = mid + side; r = (mid - side) * (1.0 - 0.5 * a) + hr * 0.5 * a;
            }
        }

    private:
        void swapVerb()
        {
            vi = 1 - vi;
            verbs[(size_t) vi].reset();
            verbs[(size_t) vi].set (vSize, vRt, 6500.0, 0.6);
            oldVerbG = 1.0; oldVerbLv = 1.0; oldVerbOut = false;
        }

        void coefs()
        {
            const double cut = 9000.0 * std::pow (0.07, a_[muffle].now);
            for (auto& l : muffleA) l.c = sk::lpCoef (cut, sr);
            for (auto& l : muffleB) l.c = sk::lpCoef (cut, sr);
            for (auto& l : drownLp) l.c = sk::lpCoef (900.0 - 500.0 * a_[drown].now, sr);
            bits = std::pow (2.0, 12.0 - 8.0 * a_[crush].now);
            holdLen = 1 + (int) (a_[crush].now * 7.0);
            ringHz = 90.0 * std::pow (8.0, a_[ring].now);
        }

        void glide()
        {
            bool busy = false;
            for (size_t t = 1; t < kNumTypes; ++t)
            {
                if (a_[t].left > 0) { a_[t].next(); busy = true; }
                if (on[t] == onT[t]) continue;
                busy = true;
                on[t] = onT[t] > on[t] ? std::min (1.0, on[t] + 1.0 / fade) : std::max (0.0, on[t] - 1.0 / fade);
                if (t == reverb && on[t] == 0.0)   // gone: it starts empty the next time
                {
                    verbs[(size_t) vi].reset(); shimRing.clear(); shimFb = 0.0; verbWait = 0;
                    if (oldVerbG > 0.0) oldVerbG = 0.0;
                    verbs[(size_t) vi].set (vSize, vRt, 6500.0, 0.6);
                }
            }
            if (! busy || (++tick & 15) == 0) coefs();
            moving = busy;
        }

        double sr = 48000.0, beat = 24000.0, beatT = 24000.0, pb = 0.0;   // pb: the place in the song, in beats
        double oldOff = 0.0, oldWin = 24000.0, oldX = 0.0;                // where the beat effects were before a jump, and how much of it is left
        std::array<Glide, kNumTypes> a_;                                  // the amounts
        std::array<double, kNumTypes> on {}, onT {};                      // each effect's fade
        std::array<sk::Ring, 2> echoRing, pitchRing, chorusRing, revRing, drownRing;
        sk::Ring wideRing, shimRing;
        std::array<sk::Shifter, 2> pitchSh, shimSh;
        std::array<sk::Lp1, 2> muffleA, muffleB, drownLp, echoLp;
        std::array<sk::Fdn8, 2> verbs;
        double echoT = 0.5, echoD = 12000, echoOld = 12000, echoX = 0, bits = 4096, heldL = 0, heldR = 0, ringPh = 0, ringHz = 200, chorusPh = 0;
        double drownPh = 0, gateNow = 1, shimFb = 0, vSize = 1, vRt = 1, oldVerbG = 0, oldVerbLv = 0;
        int holdN = 0, holdLen = 1, fade = 960, tick = 0, vi = 0, verbWait = 0;
        bool fresh = true, moving = false, oldVerbOut = false;
    };

}
