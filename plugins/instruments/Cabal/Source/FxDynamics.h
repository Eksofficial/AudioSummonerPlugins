#pragma once
// Transient (after Anvil) and Compressor (after Chisel). One detector for all speakers, so the picture never leans.
#include "FxCore.h"
#include "../../../console/Anvil/Source/AnvilDsp.h"
#include <memory>
namespace cnc { namespace fx
{
    // the loudest sample of the last moment: up at once, held, then a quick fall, so a low note does not ripple the gain
    struct PeakHold { float h = 0; int left = 0, len = 1; float fall = 0.99f; void set (double sr, double holdS, double fallS) { len = std::max (1, (int) (holdS * sr)); fall = (float) std::exp (-1.0 / (fallS * sr)); } void clear() { h = 0; left = 0; } float run (float a) { if (a >= h) { h = a; left = len; } else if (left > 0) --left; else { h *= fall; if (a > h) h = a; } return h; } };

    // Anvil's engine (plugins/console/Anvil) with few dials: its four bands (split at 180, 900 and 3500 Hz) share one Attack, Sustain and Drive; Focus
    // picks the bands, Tilt leans towards the lows or the highs, and one saturator serves all four. Anvil's limiter is off: Cabal has its own.
    struct Transient : Module
    {
        double sr = 48000; std::unique_ptr<anv::Dsp> anvil; History hg, hl; float gNow = 0, lNow = 0, gain = 0;
        void prepare (double s, std::uint32_t) override { sr = s; anvil = std::make_unique<anv::Dsp>(); anvil->setLimiter (false); anvil->prepare (s); hg.prepare (s); hl.prepare (s); reset(); }
        void reset() override { anvil->reset(); gain = gNow = lNow = 0; hg.reset(); std::fill (hg.v, hg.v + 256, 0.5f); hl.reset(); }
        bool ownMix() const override { return true; }
        bool fadesIn() const override { return true; }         // Anvil is 20 samples late
        bool lfe() const override { return true; }             // Anvil keeps the LFE in time, and shapes it only when the lows are in focus
        int hold() const override { return (int) (0.25 * sr); }
        void tick (const Ctx& c, bool) override
        {
            static const float focus[4][4] = { { 1, 1, 1, 1 }, { 1, 0, 0, 0 }, { 0, 1, 1, 0 }, { 0, 0, 0, 1 } };
            static const int satType[6] = { 0, 4, 1, 2, 3, 5 };      // Cabal's list (Tape, Clip, Tube, Diode, Fold, Fuzz) in Anvil's
            const int range = c.opt (xTransient, 0, 3), type = satType[c.opt (xTransient, 2, 5)];
            const float atk = c.p (xTransient, 0) / 15.0f, sus = c.p (xTransient, 1) / 15.0f, tilt = c.p (xTransient, 2) * 0.01f, drive = c.p (xTransient, 3);
            float v[anv::kNumParams]; for (int i = 0; i < anv::kNumParams; ++i) v[i] = anv::kParams[i].def;
            for (int b = 0; b < 4; ++b)
            {
                const float w = focus[range][b] * std::clamp (1.0f + tilt * ((float) b - 1.5f) / 1.5f, 0.0f, 2.0f);
                v[anv::pAtk0 + b] = std::clamp (100.0f * atk * w + 100.0f * c.m (xTransient, b) / 15.0f, -100.0f, 100.0f); v[anv::pSus0 + b] = std::clamp (100.0f * sus * w + 100.0f * c.m (xTransient, 4 + b) / 15.0f, -100.0f, 100.0f);      // each band's own on top
                v[anv::pDrv0 + b] = std::clamp (drive * w, 0.0f, 100.0f); v[anv::pType0 + b] = (float) type;
            }
            v[anv::pX1] = 180; v[anv::pX2] = 900; v[anv::pX3] = 3500; v[anv::pRange] = 15; v[anv::pLfe] = range <= 1 ? 1.0f : 0.0f;
            v[anv::pOver] = sr < 64000 ? 1.0f : 0.0f;          // at 88 kHz and up the folded harmonics lie out of hearing, and this is half the work
            v[anv::pOutput] = c.p (xTransient, 4); v[anv::pMix] = c.send ? 100.0f : c.p (xTransient, 5);
            anvil->setParams (v);
            hg.tick (std::clamp (0.5f + gNow / 36.0f, 0.0f, 1.0f)); hl.tick (dbTo01 (gainToDb (lNow), -60)); lNow *= 0.8f; gNow = gain;
        }
        void run (const Ctx&, float* const* x, int nch, int n) override
        {
            double in[8] = {}, out[8];
            for (int i = 0; i < n; ++i)
            {
                for (int c = 0; c < nch; ++c) { in[c] = x[c][i]; if (c != 3) lNow = std::max (lNow, std::abs (x[c][i])); }
                anvil->processMulti (in, nch, out);
                for (int c = 0; c < nch; ++c) x[c][i] = (float) out[c];
            }
            gain = 0; for (int b = 0; b < 4; ++b) { const float g = (float) anvil->bandGain (b); if (std::abs (g) > std::abs (gain)) gain = g; }
            if (std::abs (gain) > std::abs (gNow)) gNow = gain;
        }
        void view (float* a, float* b, float& pos) const override { hg.copy (a); hl.copy (b); pos = std::clamp (0.5f + gain / 36.0f, 0.0f, 1.0f); }
    };

    // dB taken off a sound at `db`: the curve the display draws
    inline float compReduction (float db, float thr, float ratio, float knee) { const float s = 1.0f - 1.0f / std::max (1.0f, ratio), o = db - thr; if (2 * o <= -knee) return 0; if (knee > 0 && 2 * std::abs (o) < knee) { const float q = o + knee * 0.5f; return s * q * q / (2 * knee); } return s * o; }
    struct Comp : Module
    {
        double sr = 48000; int key = 0; PeakHold ph; float red = 0; Glide make, thr, ratio, knee; double kA = 0, kR = 0; SvfC cK; Glide cutOn; Svf hp[8]; History hr, hi; float rTop = 0, lTop = 0;
        // three bands (option B): split at two places (Linkwitz-Riley, so they add up with only the phase turned), each with its own threshold, drive and level.
        // Drive runs at twice the rate; the mix with the unprocessed bands is made there too, so both sides have the same phase.
        bool bands = false; OsDesign od; SvfC c1, c2; Glide off[3], drG[3], drN[3], drA[3], lev[3], mixG; PeakHold bph[3]; float bred[3] = {};
        struct Ch { Svf lo[2], up[2], mid[2], top[2], turn; Over u[3], d; } ch[8];
        void prepare (double s, std::uint32_t) override { sr = s; hr.prepare (s); hi.prepare (s); ph.set (s, 0.008, 0.002); bph[0].set (s, 0.012, 0.004); bph[1].set (s, 0.006, 0.002); bph[2].set (s, 0.002, 0.001); reset(); }
        void reset() override { ph.clear(); red = 0; for (auto& f : hp) f.clear(); hr.reset(); hi.reset(); rTop = lTop = 0; for (auto& c : ch) c = Ch(); for (auto& p : bph) p.clear(); for (auto& r : bred) r = 0; }
        int hard (const Ctx& c) const override { return c.opt (xComp, 1, 1); }
        void apply (const Ctx& c) override { bands = c.opt (xComp, 1, 1) != 0; reset(); }
        bool ownMix() const override { return bands; }
        bool lfe() const override { return true; }
        int hold() const override { return (int) (0.05 * sr + 8.0 / std::max (kR, 1.0e-7)); }
        void tick (const Ctx& c, bool snap) override
        {
            const float k = c.k10; thr.aim (c.p (xComp, 0), k, snap); ratio.aim (c.p (xComp, 1), k, snap); knee.aim (c.p (xComp, 2), k, snap); kA = timeK (c.p (xComp, 3) * 0.001, sr); kR = timeK (c.p (xComp, 4) * 0.001, sr); cK.set (sr, c.p (xComp, 5)); cutOn.aim (std::clamp ((c.p (xComp, 5) - 20.0f) / 4.0f, 0.0f, 1.0f), k, snap);
            const bool autoUp = c.m (xComp, 0) > 0.5f; auto lift = [&c, autoUp] (float t) { return autoUp ? 0.5f * compReduction (0.0f, t, c.p (xComp, 1), c.p (xComp, 2)) : 0.0f; };      // Auto makeup: half of what a full-scale sound loses
            make.aim (dbToGain (c.p (xComp, 6) + (bands ? 0.0f : lift (c.p (xComp, 0)))), k, snap); key = c.opt (xComp, 0, kLayers);
            if (bands)
            {
                c1.set (sr, c.p (xComp, 7)); c2.set (sr, c.p (xComp, 8)); mixG.aim (c.send ? 1.0f : c.p (xComp, 18) * 0.01f, k, snap);
                for (int b = 0; b < 3; ++b)
                {
                    const float dr = c.p (xComp, 10 + 3 * b), g = dbToGain (dr); off[b].aim (c.p (xComp, 9 + 3 * b), k, snap); lev[b].aim (dbToGain (c.p (xComp, 11 + 3 * b) + lift (c.p (xComp, 0) + c.p (xComp, 9 + 3 * b))), k, snap);
                    drG[b].aim (g, k, snap); drN[b].aim (0.5f / softT (0.5f * g), k, snap); drA[b].aim (std::min (1.0f, dr / 6.0f), k, snap);
                }
                for (auto& s : ch) { for (auto* f : { s.lo, s.up, s.mid, s.top }) { f[0].flush(); f[1].flush(); } s.turn.flush(); for (auto& o : s.u) o.flush(); s.d.flush(); }
            }
            hr.tick (std::min (1.0f, rTop / 24.0f)); hi.tick (dbTo01 (gainToDb (lTop), -60)); rTop = red; lTop *= 0.8f; for (auto& f : hp) f.flush();
        }
        void run (const Ctx& c, float* const* x, int nch, int n) override
        {
            const float *kl = nullptr, *kr = nullptr; if (key && c.key) { kl = c.keyL ? c.keyL[key - 1] : nullptr; kr = c.keyR ? c.keyR[key - 1] : nullptr; if (kl) kl += c.off; if (kr) kr += c.off; }
            if (bands) { runBands (x, nch, n, key != 0, kl, kr); return; }
            float g[kBlock];
            for (int i = 0; i < n; ++i)
            {
                const float blend = cutOn.next(); float p = 0; auto hear = [&] (int s, float v) { if (blend > 0) v += ((float) hp[s].hp (cK, v) - v) * blend; p = std::max (p, std::abs (v)); };
                if (key) { hear (0, kl ? kl[i] : 0.0f); hear (1, kr ? kr[i] : kl ? kl[i] : 0.0f); } else for (int s = 0; s < nch; ++s) if (s != 3) hear (s, x[s][i]);
                const float l = ph.run (p), to = compReduction (gainToDb (l), thr.next(), ratio.next(), knee.next()); lTop = std::max (lTop, l);
                red += (to - red) * (float) (to > red ? kA : kR); rTop = std::max (rTop, red); g[i] = dbToGain (-red) * make.next();
            }
            for (int s = 0; s < nch; ++s) for (int i = 0; i < n; ++i) x[s][i] *= g[i];
        }
        void runBands (float* const* x, int nch, int n, bool keyed, const float* kl, const float* kr)
        {
            float band[3][8][kBlock], g[3][kBlock], wet[3][4][kBlock];
            for (int s = 0; s < nch; ++s)
            {
                Ch& z = ch[s];
                for (int i = 0; i < n; ++i)
                {
                    const double in = x[s][i]; double low = z.lo[1].lp (c1, z.lo[0].lp (c1, in)); const double rest = z.up[1].hp (c1, z.up[0].hp (c1, in));
                    band[2][s][i] = (float) z.top[1].hp (c2, z.top[0].hp (c2, rest)); band[1][s][i] = (float) z.mid[1].lp (c2, z.mid[0].lp (c2, rest));
                    // the low band takes the same turn of phase as the other two together
                    const double v3 = low - z.turn.s2, v1 = c2.a1 * z.turn.s1 + c2.a2 * v3, v2 = z.turn.s2 + c2.a2 * z.turn.s1 + c2.a3 * v3; z.turn.s1 = 2 * v1 - z.turn.s1; z.turn.s2 = 2 * v2 - z.turn.s2; band[0][s][i] = (float) (low - 2 * c2.k * v1);
                }
            }
            for (int i = 0; i < n; ++i)
            {
                const float t = thr.next(), ra = ratio.next(), kn = knee.next(), mk = make.next(), blend = cutOn.next(); float kp = 0;
                if (keyed) { auto hear = [&] (int s, float v) { if (blend > 0) v += ((float) hp[s].hp (cK, v) - v) * blend; kp = std::max (kp, std::abs (v)); }; hear (0, kl ? kl[i] : 0.0f); hear (1, kr ? kr[i] : kl ? kl[i] : 0.0f); kp = ph.run (kp); }
                for (int b = 0; b < 3; ++b)
                {
                    float p = 0; for (int s = 0; s < nch; ++s) if (s != 3) p = std::max (p, std::abs (band[b][s][i]));
                    const float l = keyed ? kp : bph[b].run (p), to = compReduction (gainToDb (l), t + off[b].next(), ra, kn); if (! keyed) lTop = std::max (lTop, l); else lTop = std::max (lTop, kp);
                    bred[b] += (to - bred[b]) * (float) (to > bred[b] ? kA : kR); g[b][i] = dbToGain (-bred[b]) * mk;
                    wet[b][0][i] = drG[b].next(); wet[b][1][i] = drN[b].next(); wet[b][2][i] = drA[b].next(); wet[b][3][i] = lev[b].next();
                }
                red = std::max ({ bred[0], bred[1], bred[2] }); rTop = std::max (rTop, red);
            }
            float mx[kBlock]; for (int i = 0; i < n; ++i) mx[i] = mixG.next();
            for (int s = 0; s < nch; ++s)
            {
                float sum[kBlock * 2] = {}, up[kBlock * 2];
                for (int b = 0; b < 3; ++b)
                {
                    ch[s].u[b].up (od, 1, band[b][s], up, n);
                    for (int j = 0; j < 2 * n; ++j) { const int i = j / 2; const float dry = up[j]; float y = dry * g[b][i]; y += wet[b][2][i] * (softT (y * wet[b][0][i]) * wet[b][1][i] - y); sum[j] += dry + (y * wet[b][3][i] - dry) * mx[i]; }
                }
                ch[s].d.down (od, 1, sum, x[s], n);
            }
        }
        void view (float* a, float* b, float& pos) const override { hr.copy (a); hi.copy (b); pos = std::min (1.0f, red / 24.0f); }
    };
} }
