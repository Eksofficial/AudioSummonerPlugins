#pragma once

// Vane's EXPORT page, the part without JUCE (tests/t_audit.cpp renders it): your sound (mono, at the engine's rate) through the filter once,
// a file for each speaker (L R, or L R C LFE Ls Rs, or L R C LFE Ls Rs Lsr Rsr) and a headphone fold.

#include "VaneDsp.h"
#include <functional>

namespace vne
{
    struct PassOut { std::vector<std::vector<float>> spk; std::vector<float> hpL, hpR; };

    // params: kNumParams values; bpm: the song's tempo (Orbit Sync); cancelled: asked now and then, true stops it (and returns false)
    inline bool renderPass (const std::vector<float>& src, const std::vector<float>& params, double sr, double bpm, const std::function<bool()>& cancelled, PassOut& out)
    {
        const int len = std::max (1, (int) src.size());
        const int lay = std::clamp ((int) (params[(size_t) pPassLayout] + 0.5f), 0, 2), n = lay == 0 ? 2 : (lay == 1 ? 6 : 8);
        const int kindX = std::clamp ((int) (params[(size_t) pPassKind] + 0.5f), 0, 2);
        const bool sweep = kindX == 1, fly = kindX == 2;
        const double turns = std::max (1.0, (double) params[(size_t) pTurns]);
        auto q = params; q[(size_t) pPreview] = 0.0f;
        for (int k = 0; k < 8; ++k) q[(size_t) (pSolo0 + k)] = 0.0f;                      // Solo is for listening: it left the other speakers' files silent
        Dsp d; d.prepare (sr); d.setParams (q.data()); d.setTransport (bpm, 0.0, false);   // Orbit Sync at the song's tempo (it was always 120)
        // 1.21.0: a fly-by's tail also covers the flight's delay at the far end of the path (a fixed 0.4 s could cut the flown sound off)
        double flyTail = 0.0;
        if (fly)
        {
            const double h = std::clamp ((double) params[(size_t) pFlyReach], 0.0, 89.0) * 0.017453292519943295, D = std::max (1.0, (double) params[(size_t) pFlyDist]);
            flyTail = (D / std::cos (h) - D) / 343.0 * std::max (0.0, (double) params[(size_t) pFlyDopp]) * 0.01;
        }
        const int lat = d.getLatencySamples(), tail = (int) ((0.4 + flyTail) * sr), N = len + lat + tail, most = N + (int) (3.0 * sr), win = (int) (0.1 * sr);
        out.spk.assign ((size_t) n, {});
        for (auto& v : out.spk) v.reserve ((size_t) len + (size_t) tail);
        sk::Biquad lfe; lfe.lowpass (sr, 120.0, 0.7071);
        double in[8] = {}, o[8]; int lastLoud = 0;
        // a filter still ringing at the end (a Comb, up to 3 s) goes on until 0.1 s has passed under -60 dBFS; it was cut off at 0.4 s
        for (int i = 0; i < N || (i < most && i - lastLoud < win); ++i)
        {
            if ((i & 1023) == 0 && cancelled && cancelled()) return false;
            const double x = i < (int) src.size() ? (double) src[(size_t) i] : 0.0;
            if (sweep) d.setOrbitPhase (6.283185307179586 * turns * (double) std::min (i, len) / (double) len, true);
            if (fly) d.setFlyPosition ((double) std::min (i, len) / (double) len, true);
            // a fly-by is one source, made from left and right: with the centre fed as well, the 5.1 and 7.1 files were 4.6 dB louder than the Stereo ones
            for (int c = 0; c < n; ++c) in[c] = c == 3 ? lfe.process (x) : (fly && c >= 2 ? 0.0 : x);
            d.processMulti (in, n, o);
            for (int c = 0; c < n; ++c) if (std::abs (o[c]) > 1.0e-3) lastLoud = i;
            if (i >= lat) for (int c = 0; c < n; ++c) out.spk[(size_t) c].push_back ((float) o[c]);
        }
        const size_t end = out.spk[0].size(), fade = std::min (end, (size_t) (0.01 * sr));
        for (auto& v : out.spk) for (size_t i = 0; i < fade; ++i) v[end - 1 - i] *= (float) i / (float) fade;
        out.hpL.clear(); out.hpR.clear();
        if (params[(size_t) pPassBin] > 0.5f)
        {
            // the fold adds up to eight speakers: held under the Ceiling (it went well over 0 dBFS and the file clipped)
            Binaural b; b.prepare (sr); sk::Limiter lim; lim.prepare (sr, 1.5, 80.0, true); lim.setCeiling (sk::dbToLin (params[(size_t) pCeiling]));
            const size_t la = (size_t) lim.latency(); out.hpL.resize (end); out.hpR.resize (end); double x[8] = {};
            for (size_t i = 0; i < end + la; ++i)
            {
                for (int c = 0; c < n; ++c) x[c] = i < end ? out.spk[(size_t) c][i] : 0.0;
                double l, r; b.process (x, n, l, r); lim.process (l, r, l, r);
                if (i >= la) { out.hpL[i - la] = (float) l; out.hpR[i - la] = (float) r; }
            }
        }
        return true;
    }
}
