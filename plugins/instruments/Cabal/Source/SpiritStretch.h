#pragma once

// Cabal, Witness: the smooth stretch, a phase-locked phase vocoder.
//
// Every hop it reads one window of the sound at the note's pitch, plus one hop before it. The two windows are exactly one output hop
// apart, so the phase a bin has moved between them is the phase it has to move on in the output, whatever the stretch. Each peak of the
// spectrum turns together with the bins round it (identity phase locking), and both channels turn by the same amount, so the stereo
// picture stays. A sudden rise (a hit) lets all phases start again, which keeps the hit sharp.
//
// Four windows overlap. The buffers are made once, in prepare().

#include "SpiritIdol.h"

namespace cnc
{
    class SmoothStretch
    {
    public:
        void prepare (double sampleRate)
        {
            n = sampleRate > 50000 ? 4096 : 2048; hop = n / 4; const size_t N = (size_t) n, H = N / 2 + 1;
            win.resize (N); for (int k = 0; k < n; ++k) win[(size_t) k] = (float) (0.5 - 0.5 * std::cos (2 * osc::kPi * k / n));
            rawL.assign (N + (size_t) hop, 0.0f); rawR = rawL;
            for (auto* v : { &re, &im, &pre, &pim, &tr, &ti, &olaL, &olaR }) v->assign (N, 0.0f);
            for (auto* v : { &lr, &li, &rr, &ri, &lastR, &lastI, &mr, &mi, &mag }) v->assign (H, 0.0f);
            peak.assign (H, 0); reset();
        }
        void reset() { std::fill (olaL.begin(), olaL.end(), 0.0f); std::fill (olaR.begin(), olaR.end(), 0.0f); fresh = true; at = hop; }
        int size() const { return n; }
        int step() const { return hop; }
        bool due() const { return at >= hop; }
        void next (float& l, float& r) { l = olaL[(size_t) at]; r = olaR[(size_t) at]; ++at; }

        // source (k, l, r) gives the sample k of this window in output samples: 0 .. size() - 1, and -step() .. -1 for what came before it
        template <class Source> void frame (const Source& source)
        {
            const int h = n / 2;
            for (int i = 0; i < n + hop; ++i) source (i - hop, rawL[(size_t) i], rawR[(size_t) i]);
            for (int k = 0; k < n; ++k)
            {
                const float w = win[(size_t) k]; re[(size_t) k] = w * rawL[(size_t) (hop + k)]; im[(size_t) k] = w * rawR[(size_t) (hop + k)];       // both channels in one transform
                pre[(size_t) k] = w * 0.5f * (rawL[(size_t) k] + rawR[(size_t) k]); pim[(size_t) k] = 0;
            }
            osc::fft (re.data(), im.data(), tr.data(), ti.data(), n); osc::fft (pre.data(), pim.data(), tr.data(), ti.data(), n);
            float flux = 0, all = 0;
            for (int k = 0; k <= h; ++k)
            {
                const int j = (n - k) % n; const float ar = re[(size_t) k], ai = im[(size_t) k], br = re[(size_t) j], bi = -im[(size_t) j];
                lr[(size_t) k] = 0.5f * (ar + br); li[(size_t) k] = 0.5f * (ai + bi); rr[(size_t) k] = 0.5f * (ai - bi); ri[(size_t) k] = -0.5f * (ar - br);
                mr[(size_t) k] = 0.5f * (lr[(size_t) k] + rr[(size_t) k]); mi[(size_t) k] = 0.5f * (li[(size_t) k] + ri[(size_t) k]);
                const float m = std::sqrt (mr[(size_t) k] * mr[(size_t) k] + mi[(size_t) k] * mi[(size_t) k]), before = std::sqrt (pre[(size_t) k] * pre[(size_t) k] + pim[(size_t) k] * pim[(size_t) k]);
                mag[(size_t) k] = m; all += m; flux += std::max (0.0f, m - before);
            }
            const bool start = fresh || flux > 0.5f * all; fresh = false;
            int peaks = 0;
            for (int k = 2; k < h - 1; ++k)
                if (mag[(size_t) k] > mag[(size_t) k - 1] && mag[(size_t) k] > mag[(size_t) k - 2] && mag[(size_t) k] >= mag[(size_t) k + 1] && mag[(size_t) k] >= mag[(size_t) k + 2]) peak[(size_t) peaks++] = k;
            if (peaks == 0) peak[(size_t) peaks++] = 1;
            for (int q = 0, lo = 0; q < peaks; ++q)
            {
                const int p = peak[(size_t) q], hi = q + 1 < peaks ? (p + peak[(size_t) q + 1]) / 2 + 1 : h + 1;
                float c = 1, s = 0;                             // the turn: where this peak's phase stood, against where it stood in the window before
                if (! start)
                {
                    const float ur = lastR[(size_t) p] * pre[(size_t) p] + lastI[(size_t) p] * pim[(size_t) p], ui = lastI[(size_t) p] * pre[(size_t) p] - lastR[(size_t) p] * pim[(size_t) p], u = std::sqrt (ur * ur + ui * ui);
                    if (u > 1.0e-18f) { c = ur / u; s = ui / u; }
                }
                for (int k = lo; k < hi; ++k)
                {
                    auto turn = [c, s] (float& a, float& b) { const float x = a * c - b * s; b = a * s + b * c; a = x; };
                    turn (lr[(size_t) k], li[(size_t) k]); turn (rr[(size_t) k], ri[(size_t) k]); turn (mr[(size_t) k], mi[(size_t) k]);
                    lastR[(size_t) k] = mr[(size_t) k]; lastI[(size_t) k] = mi[(size_t) k];
                }
                lo = hi;
            }
            re[0] = lr[0]; im[0] = rr[0]; re[(size_t) h] = lr[(size_t) h]; im[(size_t) h] = rr[(size_t) h];
            for (int k = 1; k < h; ++k)
            {
                re[(size_t) k] = lr[(size_t) k] - ri[(size_t) k]; im[(size_t) k] = li[(size_t) k] + rr[(size_t) k];
                re[(size_t) (n - k)] = lr[(size_t) k] + ri[(size_t) k]; im[(size_t) (n - k)] = rr[(size_t) k] - li[(size_t) k];
            }
            osc::fft (im.data(), re.data(), ti.data(), tr.data(), n);       // backwards
            const float g = 1.0f / (1.5f * (float) n);
            for (int k = 0; k < n; ++k)
            {
                const bool keep = k < n - hop; const float w = g * win[(size_t) k];
                olaL[(size_t) k] = (keep ? olaL[(size_t) (k + hop)] : 0.0f) + w * re[(size_t) k];
                olaR[(size_t) k] = (keep ? olaR[(size_t) (k + hop)] : 0.0f) + w * im[(size_t) k];
            }
            at = 0;
        }

    private:
        int n = 2048, hop = 512, at = 512; bool fresh = true;
        std::vector<float> win, rawL, rawR, re, im, pre, pim, tr, ti, olaL, olaR, lr, li, rr, ri, lastR, lastI, mr, mi, mag;
        std::vector<int> peak;
    };
}
