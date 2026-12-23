#pragma once

// Mimic DSP: the item you wear is an effect chain (its affixes), and opening
// a chest is a little show: the chest rumbles and creaks while it trembles,
// then a fanfare of bells - more notes, a bigger chord, a thump, a shine of
// your own track and a rain of coins the rarer it is. Sometimes the chest is
// a mimic: it bites, and your track gets chewed until you beat it.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkAffix.h"
#include "MimicParams.h"
#include <array>

namespace mmc
{
    class Dsp
    {
    public:
        static constexpr int NB = 64;

        struct View
        {
            float level = 0, shake = 0, bite = 0, fanfare = 0;
            int reveals = 0, hits = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            chain.prepare (sr);
            shineRing.init ((int) (0.2 * sr));
            shineSh.setWindow (0.06 * sr);
            shineSh.setCents (1200.0);
            reverb.prepare (sr, 2.0, 999u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            rumbleLp.c = sk::lpCoef (170.0, sr);
            chewLpL.c = chewLpR.c = sk::lpCoef (1400.0, sr);
            creakBp.bandpass (sr, 720.0, 6.0);
            reset();
        }

        void reset()
        {
            chain.reset(); shineRing.clear(); reverb.reset(); limiter.reset();
            for (auto& b : bells) b.on = false;
            shakeT = 0; shakeLen = 0; biting = false; biteEnv = 0; shineEnv = 0; coinsT = 0; thump = 0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode m, double lfe) { spatial.setLfe (lfe); if (m != spatial.mode()) { spatial.setMode (m); dirty = true; } }
        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }
        void command (int) {}
        void setTransport (double newBpm, double beats, bool playing) { chain.setSongPosition (beats, playing); if (std::abs (newBpm - bpm) > 0.01) { bpm = newBpm; dirty = true; } }

        // editor events: shake (seconds), reveal (rarity), bite (1 on / 0 off), hit
        void event (int type, float a, float, float)
        {
            if (type == evShake) { shakeLen = (int) (a * sr); shakeT = 0; }
            else if (type == evReveal) reveal ((int) a);
            else if (type == evBite)
            {
                biting = a > 0.5f;
                if (biting) { bell (90.0, 0.3, 0.9, 0.0, 0.0); bell (55.0, 0.4, 0.8, 0.0, 0.02); }   // the snap
                else { for (int k = 0; k < 4; ++k) bell (1400.0 - 250.0 * k, 0.08, 0.25, 0.0, 0.05 * k); bell (180.0, 0.15, 0.6, 0.0, 0.25); }   // a squeal, then the pop
                ++hits;
            }
            else if (type == evHit) { bell (210.0, 0.09, 0.8, rng.bip() * 0.3, 0.0); bell (2900.0, 0.03, 0.25, 0.0, 0.0); ++hits; }
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            // the worn item and the stack from the stash, combined per affix
            // (two of the same add up, but never past full strength)
            constexpr int NT = sk::affix::kNumTypes - 1;
            int types[NT];
            float amts[NT];
            for (int t = 0; t < NT; ++t) { types[t] = t + 1; amts[t] = v[pStack1 + t] / 100.0f; }
            if (v[pWornOn] > 0.5f)
                for (int i = 0; i < 4; ++i)
                {
                    const int t = std::max (0, std::min (sk::affix::kNumTypes - 1, (int) std::lround (v[pT1 + i * 2])));
                    if (t <= 0) continue;
                    const float a = v[pA1 + i * 2] / 100.0f;
                    amts[t - 1] = 1.0f - (1.0f - amts[t - 1]) * (1.0f - a);
                }
            chain.set (types, amts, bpm, NT);
            const int gl = (int) (0.02 * sr);
            mix.to (v[pMix] / 100.0, gl);
            fanfareLv = v[pFanfare] / 100.0;
            outGain.to (sk::dbToLin (v[pOutput]), gl);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            reverb.set (1.4, 2.4, 9000.0, 0.5);
            spatial.placePan (centre, 0.0, 0.0, 0.0);
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // the item
            double l = inL, r = inR;
            const double mx = mix.next(), og = outGain.next();
            chain.process (l, r);
            l = inL + (l - inL) * mx;
            r = inR + (r - inR) * mx;

            // the mimic chews on your track
            biteEnv += ((biting ? 1.0 : 0.0) - biteEnv) * 0.002;
            if (biteEnv > 0.001)
            {
                chewPh += bpm / 60.0 * 8.0 / sr;   // 1/32 notes
                if (chewPh >= 1.0) { chewPh -= 1.0; chewOpen = rng.chance (0.55); }
                chewG += ((chewOpen ? 1.0 : 0.08) - chewG) * 0.01;
                growlPh += 45.0 / sr; if (growlPh >= 1.0) growlPh -= 1.0;
                const double gr = 0.6 + 0.4 * sk::sin01 (growlPh);
                const double cl = chewLpL.process (l) * chewG * gr, cr = chewLpR.process (r) * chewG * gr;
                l += (cl - l) * biteEnv; r += (cr - r) * biteEnv;
            }

            spatial.begin (bus);
            double fx = 0.0;
            // the chest trembles: a rumble and wooden creaks
            if (shakeT < shakeLen)
            {
                const double u = (double) shakeT / shakeLen;
                const double rm = rumbleLp.process (rng.bip()) * (0.3 + 0.7 * u) * (0.6 + 0.4 * sk::sin01 (shakeT * 14.0 / sr)) * 1.6;
                double cr = 0.0;
                if (rng.chance (8.0 / sr * (1.0 + 3.0 * u))) creakT = (int) (0.05 * sr);
                if (creakT > 0) { cr = creakBp.process (rng.bip()) * 0.5 * creakT / (0.05 * sr); --creakT; }
                fx += (rm + cr) * fanfareLv;
                ++shakeT;
            }
            // bells
            for (auto& b : bells)
            {
                if (! b.on) continue;
                if (b.wait > 0) { --b.wait; continue; }
                const double t = b.n / sr;
                const double e = std::exp (-t / b.decay) * std::min (1.0, b.n / (0.002 * sr));
                b.ph += b.f / sr; if (b.ph >= 1.0) b.ph -= 1.0;
                b.ph2 += b.f * 2.76 / sr; if (b.ph2 >= 1.0) b.ph2 -= 1.0;
                b.ph3 += b.f * 5.4 / sr; if (b.ph3 >= 1.0) b.ph3 -= 1.0;
                const double y = (sk::sin01 (b.ph) + 0.45 * sk::sin01 (b.ph2) * std::exp (-t / (b.decay * 0.4)) + 0.2 * sk::sin01 (b.ph3) * std::exp (-t / (b.decay * 0.2))) * e * b.amp;
                bus.add (y * fanfareLv, b.pan);
                fx += y * fanfareLv * 0.5;
                if (++b.n > (int) (b.decay * 6.0 * sr)) b.on = false;
            }
            // coins raining
            if (coinsT > 0)
            {
                if (rng.chance (24.0 / sr)) bell (rng.range (3200.0, 6400.0), rng.range (0.05, 0.12), rng.range (0.08, 0.2), rng.bip() * 0.8, 0.0);
                --coinsT;
            }
            // a shine made of your track (rarer items)
            shineRing.push (0.5 * (inL + inR));
            if (shineEnv > 1.0e-4)
            {
                const double s = shineSh.process (shineRing, 0.0) * shineEnv * 0.8;
                fx += s;
                bus.add (s * fanfareLv, centre);
                shineEnv *= shineDecay;
            }
            if (thump > 1.0e-4)
            {
                thumpPh += 58.0 / sr; if (thumpPh >= 1.0) thumpPh -= 1.0;
                bus.add (sk::sin01 (thumpPh) * thump * fanfareLv, centre);
                thump *= thumpDecay;
            }
            double o[8], rl, rr;
            reverb.processMulti (fx * 0.4, o, rl, rr);
            spatial.reverb (bus, o, rl, rr);

            bus.scaleAll (og);
            bus.dryL = l * og;
            bus.dryR = r * og;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            lvl = std::max (lvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
            fanNow = std::max (fanNow * 0.9995, std::abs (fx));
        }

        void fillView (View& vw) const
        {
            vw.level = (float) std::min (1.0, lvl);
            vw.shake = shakeLen > 0 && shakeT < shakeLen ? (float) shakeT / (float) shakeLen : 0.0f;
            vw.bite = (float) biteEnv;
            vw.fanfare = (float) std::min (1.0, fanNow * 3.0);
            vw.reveals = reveals; vw.hits = hits;
        }

    private:
        struct Bell { bool on = false; int n = 0, wait = 0; double f = 1000, ph = 0, ph2 = 0, ph3 = 0, decay = 1, amp = 1; sk::Pan pan; };

        void bell (double f, double decay, double amp, double pan, double delayS)
        {
            Bell* b = nullptr;
            for (auto& q : bells) if (! q.on) { b = &q; break; }
            if (b == nullptr)   // none free: take the quietest one that is already sounding
            {
                double best = 1.0e30;
                for (auto& q : bells)
                {
                    const double lv = q.wait > 0 ? 1.0e20 : q.amp * std::exp (-q.n / (q.decay * sr));
                    if (lv < best) { best = lv; b = &q; }
                }
            }
            b->on = true; b->n = 0; b->wait = (int) (delayS * sr);
            b->f = f; b->decay = decay; b->amp = amp; b->ph = b->ph2 = b->ph3 = 0.0;
            spatial.placePan (b->pan, pan * 1.2, 0.1, pan);
        }

        void reveal (int rarity)
        {
            rarity = std::max (0, std::min (5, rarity));
            ++reveals;
            shakeLen = 0;
            static const int counts[6] = { 2, 3, 4, 5, 6, 8 };
            static const double scale[8] = { 0, 2, 4, 7, 9, 12, 14, 16 };
            const double base = 784.0;
            const double step = rarity >= 4 ? 0.075 : 0.065;
            for (int k = 0; k < counts[rarity]; ++k)
                bell (base * std::pow (2.0, scale[k] / 12.0), 0.5 + 0.15 * rarity, 0.32, (k - counts[rarity] * 0.5) * 0.15, k * step);
            const double end = counts[rarity] * step;
            if (rarity >= 2)   // a closing chord
                for (double st : { 0.0, 4.0, 7.0, rarity >= 4 ? 12.0 : 0.0 })
                    bell (base * 2.0 * std::pow (2.0, st / 12.0), 1.0 + 0.3 * rarity, 0.16, rng.bip() * 0.5, end);
            if (rarity >= 3) { thump = 0.9; thumpDecay = std::exp (-1.0 / (0.25 * sr)); }
            if (rarity >= 4) { shineEnv = 1.0; shineDecay = std::exp (-1.0 / (1.2 * sr)); coinsT = (int) ((rarity == 5 ? 3.0 : 2.0) * sr); }
            if (rarity == 5) bell (110.0, 4.0, 0.5, 0.0, end);   // a deep gong
        }

        double sr = 48000.0, bpm = 120.0;
        sk::Rng rng;
        std::array<float, kNumParams> last {};
        bool dirty = true, biting = false, chewOpen = true;
        sk::affix::Glide mix, outGain;
        double fanfareLv = 0.7, lvl = 0, fanNow = 0;
        sk::affix::Chain chain;
        std::array<Bell, NB> bells;
        int shakeT = 0, shakeLen = 0, creakT = 0, coinsT = 0, reveals = 0, hits = 0;
        sk::Lp1 rumbleLp, chewLpL, chewLpR;
        sk::Biquad creakBp;
        double biteEnv = 0, chewPh = 0, chewG = 1, growlPh = 0;
        sk::Ring shineRing;
        sk::Shifter shineSh;
        double shineEnv = 0, shineDecay = 0.99, thump = 0, thumpDecay = 0.99, thumpPh = 0;
        sk::Pan centre;
        sk::Fdn8 reverb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
    };
}
