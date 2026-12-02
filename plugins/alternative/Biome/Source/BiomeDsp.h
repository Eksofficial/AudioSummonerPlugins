#pragma once

// Biome DSP (plain C++): an ambience made only of your own sounds.
//
//   Spots: six layers of one-shots. Each layer fires at random times (a Poisson process at its Density, scaled by Activity) and plays one of the
//          sounds in its four slots, placed somewhere round you: a random bearing, a distance between 2 m and the layer's Range (more of them
//          near than far), sometimes up. The farther it is the quieter, the duller (air absorption) and the later it arrives (343 m/s); the room
//          send grows with the distance. Every play is varied (pitch, level, where it starts, how long it lasts).
//   Beds:  two loops under it all. Each bed plays its two sounds one after the other as a seamless loop; the two halves of a bed are the same
//          sound offset in time, so it is wide.
//   Everything goes to one bus (stereo, binaural, 5.1 or 7.1 by SkSpatial), a reverb sized by the Environment, and a limiter.
//
// Nothing is generated. With no sound in a layer, the layer is silent. The view hands the editor every live voice (bearing, distance, level)
// so the window can show the simulation: you in the middle, the sounds where they are.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "BiomeParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace bio
{
    class Dsp
    {
    public:
        static constexpr int kVoices = 32;
        static constexpr int kShown = 24;

        struct Dot { float az = 0, dist = 0, level = 0; int layer = 0; };   // az radians (0 = ahead, + = right), dist 0..1 of the layer's range ... of 250 m
        struct View
        {
            std::array<Dot, kShown> dots {};
            int n = 0;
            std::array<float, kSpots> flash {};     // a layer that has just fired
            std::array<float, kBeds> bedLevel {};
            std::array<float, kSlots> slotLen {};
            float level = 0.0f;
            int fired = 0;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kSlotSeconds * sr);
            mAudio.assign ((size_t) kSlots * (size_t) cap, 0.0f);
            mMeta.assign ((size_t) kSlots * 3, 0.0f);
            spatial.prepare (sr);
            limiter.prepare (sr);
            reverb.prepare (sr, 2.0, 7717u);
            for (auto& v : voices) v = Voice();
            for (auto& b : beds) b = Bed();
            prm.fill (0.0f); for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            derive();
            reset();
        }

        void reset()
        {
            rng.seed (seed);
            for (auto& v : voices) v.on = false;
            for (int l = 0; l < kSpots; ++l) scheduleNext (l, true);
            for (auto& b : beds) { b.pos = 0.0; b.pos2 = 0.0; }
            reverb.reset(); limiter.reset();
            level = 0.0; fired = 0; for (auto& f : flash) f = 0.0f;
        }

        void regenerate (unsigned int s) { seed = s ? s : 1u; rng.seed (seed); }
        void setOutput (sk::OutMode m, double lfe) { spatial.setLfe (lfe); if (m != spatial.mode()) spatial.setMode (m); }
        void setTransport (double, double, bool) {}
        void command (int) {}
        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }

        // ---- your sounds (saved with the session): slot s holds cap samples; meta: length, peak, flag
        int memSlots() const { return kSlots; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool) {}
        void memorySwapped()
        {
            if ((int) mAudio.size() < kSlots * cap || (int) mMeta.size() < kSlots * 3)
            {
                mAudio.assign ((size_t) kSlots * (size_t) cap, 0.0f);
                mMeta.assign ((size_t) kSlots * 3, 0.0f);
            }
            ++memVersion;
        }

        void setParams (const float* v)
        {
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            derive();
        }

        //======================================================================
        inline void process (double, double, double* out)
        {
            sk::Bus bus, tail;
            spatial.begin (bus); spatial.begin (tail);
            double send = 0.0;

            // the one-shots
            for (int l = 0; l < kSpots; ++l)
                if (--nextIn[(size_t) l] <= 0) { if (prm[(size_t) (pDen0 + l)] * activity > 0.001) fire (l); scheduleNext (l, false); }
            for (auto& v : voices)
            {
                if (! v.on) continue;
                if (v.wait > 0) { --v.wait; continue; }
                const double x = readSlot (v.slot, v.pos);
                v.pos += v.inc;
                const double ph = v.age++;
                const double fin = std::min (1.0, ph / (0.004 * sr)), fout = std::min (1.0, (v.endAt - v.pos) / std::max (1.0, v.inc * 0.02 * sr));
                v.lp += v.lpC * (x - v.lp);
                const double s = v.lp * v.gain * fin * std::max (0.0, fout);
                sk::approach (v.pan, v.panTgt, 0.002, bus.n);
                bus.add (s, v.pan);
                send += s * v.send;
                if (v.pos >= v.endAt || v.pos >= (double) v.len) v.on = false;
            }

            // the beds: slot 1 is the left half, slot 2 (if loaded) the right half; with one sound the right half is the same sound 37 % round the loop
            for (int b = 0; b < kBeds; ++b)
            {
                const double g = bedG[(size_t) b];
                if (g < 1.0e-4) continue;
                auto& bd = beds[(size_t) b];
                const int s1 = bedFirst (b), s2 = s1 + 1;
                if (! loaded (s1) && ! loaded (s2)) continue;
                const int sa = loaded (s1) ? s1 : s2, sb = loaded (s2) && sa == s1 ? s2 : sa;
                const int la = slotLen (sa), lb = slotLen (sb);
                const int xa = std::max (1, std::min (la / 4, (int) (0.5 * sr))), xb = std::max (1, std::min (lb / 4, (int) (0.5 * sr)));
                const double La = (double) (la - xa), Lb = (double) (lb - xb);
                const double a = loopRead (sa, bd.pos, la, xa) * slotNorm (sa);
                const double c = loopRead (sb, bd.pos2 + (sb == sa ? 0.37 * La : 0.0), lb, xb) * slotNorm (sb);
                bd.pos += 1.0; if (bd.pos >= La) bd.pos -= La;
                bd.pos2 += 1.0; if (bd.pos2 >= Lb) bd.pos2 -= Lb;
                const double w = bedWide[(size_t) b], mono = 0.5 * (a + c);
                const double l = mono + w * (a - mono), r = mono + w * (c - mono);
                bus.add (l * g, bedPanL); bus.add (r * g, bedPanR);
                send += 0.25 * g * (l + r);
                bedLvlNow[(size_t) b] += (std::abs (l + r) * g - bedLvlNow[(size_t) b]) * 0.0005;
            }

            // the room
            double lines[8], rL = 0.0, rR = 0.0;
            reverb.processMulti (send * roomG, lines, rL, rR);
            spatial.reverb (tail, lines, rL, rR);
            bus.mix (tail);
            bus.scaleAll (outG);
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            for (int i = spatial.outputs(); i < sk::MaxOut; ++i) out[i] = 0.0;
            level = std::max (level * 0.9998, std::abs (out[0]) + std::abs (out[1]));
        }

        void fillView (View& vw) const
        {
            int n = 0;
            for (const auto& v : voices)
                if (v.on && n < kShown) vw.dots[(size_t) n++] = { (float) v.az, (float) (v.dist / 250.0), (float) std::min (1.0, v.gain * 3.0), v.layer };
            vw.n = n;
            for (int l = 0; l < kSpots; ++l) vw.flash[(size_t) l] = (float) flash[(size_t) l];
            for (int b = 0; b < kBeds; ++b) vw.bedLevel[(size_t) b] = (float) std::min (1.0, bedLvlNow[(size_t) b] * 4.0);
            for (int s = 0; s < kSlots; ++s) vw.slotLen[(size_t) s] = (float) (meta (s, 0) / sr);
            vw.level = (float) std::min (1.0, level * 1.5); vw.fired = fired;
        }

    private:
        struct Voice
        {
            bool on = false;
            int slot = 0, len = 0, layer = 0, wait = 0;
            double pos = 0, inc = 1, endAt = 0, gain = 0, lp = 0, lpC = 1, send = 0, az = 0, dist = 0, age = 0;
            sk::Pan pan, panTgt;
        };
        struct Bed { double pos = 0, pos2 = 0; };

        float meta (int s, int k) const { return (int) mMeta.size() >= (s + 1) * 3 ? mMeta[(size_t) (s * 3 + k)] : 0.0f; }
        int slotLen (int s) const { return std::min (cap, (int) meta (s, 0)); }
        bool loaded (int s) const { return slotLen (s) >= 256; }
        double readSlot (int s, double p) const
        {
            const int i = (int) p; if (i < 0 || i + 1 >= cap) return 0.0;
            const double f = p - (double) i; const float* a = mAudio.data() + (size_t) s * (size_t) cap;
            return a[i] * (1.0 - f) + a[i + 1] * f;
        }
        // a seamless loop: the last xf samples crossfade into the first
        double loopRead (int s, double p, int len, int xf) const
        {
            const double L = (double) (len - xf);
            while (p >= L) p -= L;
            const double x = readSlot (s, p);
            if (p < (double) xf)
            {
                const double w = p / (double) xf;
                return x * std::sin (w * 1.5707963267948966) + readSlot (s, L + p) * std::cos (w * 1.5707963267948966);
            }
            return x;
        }
        double slotNorm (int s) const { const float pk = meta (s, 1); return pk > 0.02f ? 0.5 / (double) pk : 1.0; }

        void scheduleNext (int l, bool first)
        {
            const double perMin = prm[(size_t) (pDen0 + l)] * activity;
            if (perMin <= 0.001) { nextIn[(size_t) l] = (int) (5.0 * sr); return; }
            const double mean = 60.0 / perMin;
            const double t = -std::log (std::max (1.0e-6, rng.uni())) * mean * (first ? 0.5 : 1.0);
            nextIn[(size_t) l] = std::max (1, (int) (std::min (t, 120.0) * sr));
        }

        void fire (int l)
        {
            int cand[kSpotSlots], k = 0;
            for (int i = 0; i < kSpotSlots; ++i) if (loaded (spotFirst (l) + i)) cand[k++] = spotFirst (l) + i;
            if (k == 0) return;
            Voice* v = nullptr;
            for (auto& x : voices) if (! x.on) { v = &x; break; }
            if (v == nullptr) return;
            const int slot = cand[rng.below (k)];
            const double var = variation, range = std::max (3.0, (double) prm[(size_t) (pRng0 + l)]);
            // where: any bearing; more near than far
            const double az = rng.range (-sk::pi, sk::pi), u = rng.uni();
            const double dist = 2.0 + (range - 2.0) * std::pow (u, 1.6);
            const double el = rng.chance (height) ? rng.range (0.1, 0.7) : 0.0;
            const double pitchSt = rng.bip() * prm[(size_t) (pPit0 + l)] * 0.01 * 6.0 * (0.4 + 0.6 * var);
            const double inc = std::pow (2.0, pitchSt / 12.0);
            const int len = slotLen (slot);
            const double skip = var * 0.15 * rng.uni() * (double) len, keep = 1.0 - 0.5 * var * rng.uni();
            const double lvl = sk::dbToLin (prm[(size_t) (pLvl0 + l)]) * slotNorm (slot) * sk::dbToLin (rng.bip() * 3.0 * var);
            v->on = true; v->slot = slot; v->len = len; v->layer = l; v->pos = skip; v->inc = inc; v->age = 0;
            v->endAt = skip + ((double) len - skip) * keep;
            v->gain = lvl * 4.0 / (4.0 + dist);                        // a little more than inverse distance: 1 at 0 m, near 0.3 at 10 m
            const double cutoff = 18000.0 / (1.0 + dist * air * 0.12);
            v->lpC = 1.0 - std::exp (-6.283185307179586 * std::min (cutoff, 0.45 * sr) / sr); v->lp = 0.0;
            v->send = 0.08 + 0.8 * std::min (1.0, dist / range);
            v->wait = (int) (std::min (dist, 250.0) / 343.0 * sr);
            v->az = az; v->dist = dist;
            spatial.placePan (v->panTgt, az, el, std::sin (az));
            v->pan = v->panTgt;
            flash[(size_t) l] = 1.0f; ++fired;
        }

        void derive()
        {
            activity = prm[(size_t) pActivity] * 0.01; variation = prm[(size_t) pVariation] * 0.01; air = prm[(size_t) pAir] * 0.01 * 2.0;
            height = prm[(size_t) pHeight] * 0.01 * 0.6; roomG = prm[(size_t) pRoom] * 0.01 * 0.9;
            outG = sk::dbToLin (prm[(size_t) pLevel]);
            limiter.setCeiling (sk::dbToLin (prm[(size_t) pCeiling]));
            const int e = std::clamp ((int) std::lround (prm[(size_t) pEnv]), 0, 6);
            reverb.set (kEnvSize[e], kEnvDecay[e], kEnvDamp[e], 1.0);
            for (int b = 0; b < kBeds; ++b)
            {
                bedG[(size_t) b] = prm[(size_t) (pBLvl0 + b)] <= -47.9f ? 0.0 : sk::dbToLin (prm[(size_t) (pBLvl0 + b)]);
                bedWide[(size_t) b] = prm[(size_t) (pBWide0 + b)] * 0.01;
            }
            spatial.bed (bedPanL, -1, 0.9, 0.1); spatial.bed (bedPanR, 1, 0.1, 0.9);
        }

        double sr = 48000.0;
        int cap = 0, memVersion = 0, fired = 0;
        unsigned int seed = 1u;
        std::array<float, kNumParams> prm {};
        std::vector<float> mAudio, mMeta;
        std::array<Voice, kVoices> voices {};
        std::array<Bed, kBeds> beds {};
        std::array<int, kSpots> nextIn {};
        std::array<double, kBeds> bedG {}, bedWide {}, bedLvlNow {};
        std::array<float, kSpots> flash {};
        double activity = 1.0, variation = 0.6, air = 1.0, height = 0.2, roomG = 0.3, outG = 1.0, level = 0.0;
        sk::Rng rng;
        sk::Spatial spatial;
        sk::Pan bedPanL, bedPanR;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
    };
}
