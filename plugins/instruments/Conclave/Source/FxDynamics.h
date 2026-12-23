#pragma once
// Transient (after Anvil) and Compressor (after Chisel). One detector for all speakers, so the picture never leans.
#include "FxCore.h"
namespace cnc { namespace fx
{
    // the loudest sample of the last moment: up at once, held, then a quick fall, so a low note does not ripple the gain
    struct PeakHold { float h = 0; int left = 0, len = 1; float fall = 0.99f; void set (double sr, double holdS, double fallS) { len = std::max (1, (int) (holdS * sr)); fall = (float) std::exp (-1.0 / (fallS * sr)); } void clear() { h = 0; left = 0; } float run (float a) { if (a >= h) { h = a; left = len; } else if (left > 0) --left; else { h *= fall; if (a > h) h = a; } return h; } };
    inline float peakOf (float* const* x, int nch, int i) { float p = 0; for (int c = 0; c < nch; ++c) if (c != 3) p = std::max (p, std::abs (x[c][i])); return p; }
    inline float clip09 (float x) { return softLimit (x, 0.6f, 1.0f); }

    struct Transient : Module
    {
        double sr = 48000; OsDesign od; int range = 0; bool mid = false, clip = false; Glide atk, sus, out, mix; PeakHold ph; float slow = -70, body = 0, gain = 0; double kSlow = 0, kBody = 0, kBack = 0, kG = 0; SvfC cL, cH;
        struct Ch { Svf lo, hi; Over a, b; } ch[8]; Svf dLo[8], dHi[8]; History hg, hl; float gNow = 0, lNow = 0;
        void prepare (double s, std::uint32_t) override { sr = s; hg.prepare (s); hl.prepare (s); ph.set (s, 0.004, 0.012); cL.set (s, 180); cH.set (s, 3500); kG = timeK (0.0006, s); kBack = timeK (0.004, s); reset(); }
        void reset() override { for (auto& c : ch) c = Ch(); for (auto& f : dLo) f.clear(); for (auto& f : dHi) f.clear(); ph.clear(); slow = -70; body = gain = 0; hg.reset(); std::fill (hg.v, hg.v + 256, 0.5f); hl.reset(); }
        int hard (const Ctx& c) const override { return c.opt (xTransient, 0, 3) * 4 + c.opt (xTransient, 1, 1) * 2 + c.opt (xTransient, 2, 1); }
        void apply (const Ctx& c) override { range = c.opt (xTransient, 0, 3); mid = c.opt (xTransient, 1, 1) == 1; clip = c.opt (xTransient, 2, 1) == 1; for (auto& s : ch) s = Ch(); }
        bool ownMix() const override { return true; }
        bool lfe() const override { return range == 0 || range == 1; }
        int hold() const override { return (int) (0.25 * sr); }
        void tick (const Ctx& c, bool snap) override
        {
            atk.aim (c.p (xTransient, 0), c.k10, snap); sus.aim (c.p (xTransient, 1), c.k10, snap); kSlow = timeK (c.p (xTransient, 2) * 0.001, sr); kBody = timeK (c.p (xTransient, 3) * 0.0004, sr); out.aim (dbToGain (c.p (xTransient, 4)), c.k10, snap); mix.aim (c.send ? 1.0f : c.p (xTransient, 5) * 0.01f, c.k10, snap);
            hg.tick (std::clamp (0.5f + gNow / 36.0f, 0.0f, 1.0f)); hl.tick (dbTo01 (gainToDb (lNow), -60)); lNow *= 0.8f; gNow = gain;
            for (auto& s : ch) { s.lo.flush(); s.hi.flush(); s.a.flush(); s.b.flush(); } for (auto& f : dLo) f.flush(); for (auto& f : dHi) f.flush();
        }
        void run (const Ctx&, float* const* x, int nch, int n) override
        {
            float g[kBlock]; Unit un[4]; const int nu = units (nch, un);
            for (int i = 0; i < n; ++i)
            {
                float p = 0;
                auto hear = [&] (int c, float v) { if (range == 1) v = (float) dLo[c].lp (cL, v); else if (range == 3) v = (float) dHi[c].hp (cH, v); else if (range == 2) v = (float) dHi[c].lp (cH, dLo[c].hp (cL, v)); p = std::max (p, std::abs (v)); };
                if (mid) for (int j = 0; j < nu; ++j) hear (un[j].l, un[j].r < 0 ? x[un[j].l][i] : 0.5f * (x[un[j].l][i] + x[un[j].r][i]));
                else for (int c = 0; c < nch; ++c) if (c != 3) hear (c, x[c][i]);
                const float l = ph.run (p), db = std::max (-70.0f, gainToDb (l)); lNow = std::max (lNow, l);
                slow = db < slow ? slow + (db - slow) * (float) kBack : slow + (db - slow) * (float) kSlow;
                const float a = std::clamp ((db - slow - 1.0f) / 11.0f, 0.0f, 1.0f), here = std::clamp ((db + 66.0f) / 12.0f, 0.0f, 1.0f), to = (1.0f - a) * here;
                body += (to - body) * (float) (to > body ? kBody : kBack);
                gain += (atk.next() * a + sus.next() * body - gain) * (float) kG; g[i] = dbToGain (gain);
            }
            const float m0 = mix.v, o0 = out.v;
            for (int c = 0; c < nch; ++c)
            {
                if (c == 3 && ! lfe()) continue;
                Ch& s = ch[c]; float m = m0, o = o0, y[kBlock];
                for (int i = 0; i < n; ++i)
                {
                    const float v = x[c][i]; float b = v; if (range == 1 && c != 3) b = (float) s.lo.lp (cL, v); else if (range == 3) b = (float) s.hi.hp (cH, v); else if (range == 2) b = (float) s.hi.lp (cH, s.lo.hp (cL, v));
                    o += out.d; y[i] = (v + b * (g[i] - 1.0f)) * o;
                }
                if (! clip) { for (int i = 0; i < n; ++i) { m += mix.d; x[c][i] += (y[i] - x[c][i]) * m; } continue; }
                float u[kBlock * 2], w[kBlock * 2]; s.a.up (od, 1, x[c], u, n); s.b.up (od, 1, y, w, n);
                for (int i = 0; i < n; ++i) { m += mix.d; for (int k = i * 2; k < i * 2 + 2; ++k) w[k] = u[k] + (clip09 (w[k]) - u[k]) * m; }
                s.a.down (od, 1, w, x[c], n);
            }
            mix.skip (n); out.skip (n); if (std::abs (gain) > std::abs (gNow)) gNow = gain;
        }
        void view (float* a, float* b, float& pos) const override { hg.copy (a); hl.copy (b); pos = std::clamp (0.5f + gain / 36.0f, 0.0f, 1.0f); }
    };

    // dB taken off a sound at `db`: the curve the display draws
    inline float compReduction (float db, float thr, float ratio, float knee) { const float s = 1.0f - 1.0f / std::max (1.0f, ratio), o = db - thr; if (2 * o <= -knee) return 0; if (knee > 0 && 2 * std::abs (o) < knee) { const float q = o + knee * 0.5f; return s * q * q / (2 * knee); } return s * o; }
    struct Comp : Module
    {
        double sr = 48000; int key = 0; PeakHold ph; float red = 0; Glide make, thr, ratio, knee; double kA = 0, kR = 0; SvfC cK; Glide cutOn; Svf hp[8]; History hr, hi; float rTop = 0, lTop = 0;
        void prepare (double s, std::uint32_t) override { sr = s; hr.prepare (s); hi.prepare (s); ph.set (s, 0.008, 0.002); reset(); }
        void reset() override { ph.clear(); red = 0; for (auto& f : hp) f.clear(); hr.reset(); hi.reset(); rTop = lTop = 0; }
        bool lfe() const override { return true; }
        int hold() const override { return (int) (0.05 * sr + 8.0 / std::max (kR, 1.0e-7)); }
        void tick (const Ctx& c, bool snap) override
        {
            const float k = c.k10; thr.aim (c.p (xComp, 0), k, snap); ratio.aim (c.p (xComp, 1), k, snap); knee.aim (c.p (xComp, 2), k, snap); kA = timeK (c.p (xComp, 3) * 0.001, sr); kR = timeK (c.p (xComp, 4) * 0.001, sr); cK.set (sr, c.p (xComp, 5)); cutOn.aim (std::clamp ((c.p (xComp, 5) - 20.0f) / 4.0f, 0.0f, 1.0f), k, snap); make.aim (dbToGain (c.p (xComp, 6)), k, snap); key = c.opt (xComp, 0, kLayers);
            hr.tick (std::min (1.0f, rTop / 24.0f)); hi.tick (dbTo01 (gainToDb (lTop), -60)); rTop = red; lTop *= 0.8f; for (auto& f : hp) f.flush();
        }
        void run (const Ctx& c, float* const* x, int nch, int n) override
        {
            const float *kl = nullptr, *kr = nullptr; if (key && c.key) { kl = c.keyL ? c.keyL[key - 1] : nullptr; kr = c.keyR ? c.keyR[key - 1] : nullptr; if (kl) kl += c.off; if (kr) kr += c.off; }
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
        void view (float* a, float* b, float& pos) const override { hr.copy (a); hi.copy (b); pos = std::min (1.0f, red / 24.0f); }
    };
} }
