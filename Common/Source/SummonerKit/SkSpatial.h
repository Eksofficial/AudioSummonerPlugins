#pragma once

// Summoner Kit spatial output: stereo, 5.1, 7.1 and binaural.
//
// Engines mix into a Bus of "virtual channels" instead of a left/right pair.
// Every source is placed with an azimuth (radians, 0 = front, + = right) and
// an elevation, plus the exact left/right gains it used in stereo, so the
// stereo output stays exactly what it was.
//
//   Stereo    2 channels, the original left/right gains
//   5.1       L R C Ls Rs (+ LFE), pairwise panning around the ring
//   7.1       L R C Lss Rss Lsr Rsr (+ LFE)
//   Binaural  12 virtual speakers (8 around, 4 above) each rendered to the
//             ears with a parametric head model: interaural time difference
//             (Woodworth), head shadow, front/back colouring and a pinna cue
//             for height. The cost is fixed however many sources there are.
//
// Output channel order used by engines: 0 L, 1 R, 2 C, 3 LFE, 4 Ls/Lss,
// 5 Rs/Rss, 6 Lsr, 7 Rsr. The processor maps these onto the host's layout.

#include "SkDsp.h"

namespace sk
{
    enum class OutMode { stereo = 0, binaural = 1, surround51 = 2, surround71 = 3 };

    constexpr int MaxV = 12;     // virtual channels (binaural uses all 12)
    constexpr int MaxOut = 8;    // output channels

    struct Pan { double g[MaxV] = {}; };

    struct Bus
    {
        double v[MaxV] = {};
        double dryL = 0.0, dryR = 0.0;
        int n = 2;

        inline void clear() { for (int i = 0; i < n; ++i) v[i] = 0.0; dryL = dryR = 0.0; }
        inline void add (double s, const Pan& p) { for (int i = 0; i < n; ++i) v[i] += s * p.g[i]; }
        inline double sum() const { double s = 0.0; for (int i = 0; i < n; ++i) s += v[i]; return s; }
        inline void scale (double k) { for (int i = 0; i < n; ++i) v[i] *= k; }
        inline void mix (const Bus& o, double k = 1.0) { for (int i = 0; i < n; ++i) v[i] += o.v[i] * k; }
    };

    // Moves the gains of 'cur' toward 'tgt' (per-sample smoothing).
    inline void approach (Pan& cur, const Pan& tgt, double k, int n)
    {
        for (int i = 0; i < n; ++i) cur.g[i] += (tgt.g[i] - cur.g[i]) * k;
    }

    inline double wrapPi (double a)
    {
        while (a > pi) a -= twoPi;
        while (a <= -pi) a += twoPi;
        return a;
    }

    //==========================================================================
    class Spatial
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& r : ring) r.init ((int) (0.0015 * sr) + 8);
            lfeA.c = lfeB.c = lpCoef (100.0, sr);
            setMode (outMode, true);
        }

        void setMode (OutMode m, bool force = false)
        {
            if (m == outMode && ! force) return;
            outMode = m;
            nh = ne = 0;
            switch (m)
            {
                case OutMode::stereo:
                    nv = 2; setV (0, -90.0, 0.0, 0); setV (1, 90.0, 0.0, 1);
                    break;
                case OutMode::surround51:
                    nv = 5;
                    setV (0, -30.0, 0.0, 0); setV (1, 30.0, 0.0, 1); setV (2, 0.0, 0.0, 2);
                    setV (3, -110.0, 0.0, 4); setV (4, 110.0, 0.0, 5);
                    break;
                case OutMode::surround71:
                    nv = 7;
                    setV (0, -30.0, 0.0, 0); setV (1, 30.0, 0.0, 1); setV (2, 0.0, 0.0, 2);
                    setV (3, -90.0, 0.0, 4); setV (4, 90.0, 0.0, 5); setV (5, -150.0, 0.0, 6); setV (6, 150.0, 0.0, 7);
                    break;
                case OutMode::binaural:
                {
                    nv = 12;
                    const double hz[8] = { 0.0, 45.0, 90.0, 135.0, 180.0, -135.0, -90.0, -45.0 };
                    for (int i = 0; i < 8; ++i) setV (i, hz[i], 0.0, -1);
                    const double up[4] = { 45.0, 135.0, -135.0, -45.0 };
                    for (int i = 0; i < 4; ++i) setV (8 + i, up[i], 45.0, -1);
                    buildHeadModel();
                    break;
                }
            }
            sortRings();
            for (auto& r : ring) r.clear();
            for (auto& e : ear) for (auto& b : e) b.reset();
        }

        OutMode mode() const { return outMode; }
        bool stereo() const { return outMode == OutMode::stereo; }
        int channels() const { return nv; }
        int outputs() const { return outMode == OutMode::surround51 ? 6 : (outMode == OutMode::surround71 ? 8 : 2); }
        double azimuth (int v) const { return vAz[v]; }
        void setLfe (double amount) { lfe = amount; }

        void begin (Bus& b) const { b.n = nv; b.clear(); }

        // A point source. In stereo the given left/right gains are used as they are.
        void place (Pan& p, double az, double el, double stereoGL, double stereoGR) const
        {
            for (int i = 0; i < MaxV; ++i) p.g[i] = 0.0;
            if (stereo()) { p.g[0] = stereoGL; p.g[1] = stereoGR; return; }

            double hw = 1.0, ew = 0.0;
            if (ne > 0 && el > 0.0)
            {
                const double u = clampd (el / (pi * 0.25), 0.0, 1.0);
                hw = std::cos (u * pi * 0.5);
                ew = std::sin (u * pi * 0.5);
            }
            // keep the power the stereo gains had (a centred stereo source has power 2)
            const double g = std::sqrt (stereoGL * stereoGL + stereoGR * stereoGR);
            if (hw > 0.0) pairPan (p, hIdx, hAzS, nh, az, hw * g);
            if (ew > 0.0) pairPan (p, eIdx, eAzS, ne, az, ew * g);
        }

        // Same, from a stereo pan position (-1..1) for the stereo gains.
        void placePan (Pan& p, double az, double el, double stereoPan) const
        {
            double a, b;
            panGains (stereoPan, a, b);
            place (p, az, el, a, b);
        }

        // One half of a wide stereo bed (side -1 = left, +1 = right): in
        // surround it is spread over every speaker on that side.
        void bed (Pan& p, int side, double stereoGL, double stereoGR, double el = 0.0) const
        {
            for (int i = 0; i < MaxV; ++i) p.g[i] = 0.0;
            if (stereo()) { p.g[0] = stereoGL; p.g[1] = stereoGR; return; }
            const double power = stereoGL * stereoGL + stereoGR * stereoGR;
            int idx[MaxV], k = 0;
            for (int i = 0; i < nh; ++i)
            {
                const double a = vAz[hIdx[i]];
                if (side * std::sin (a) > 0.2) idx[k++] = hIdx[i];
            }
            if (k == 0) return;
            const double hw = ne > 0 && el > 0.0 ? std::cos (clampd (el / (pi * 0.25), 0.0, 1.0) * pi * 0.5) : 1.0;
            const double g = std::sqrt (power / k) * hw;
            for (int i = 0; i < k; ++i) p.g[idx[i]] = g;
            if (ne > 0 && el > 0.0)
            {
                const double ewg = std::sin (clampd (el / (pi * 0.25), 0.0, 1.0) * pi * 0.5) * std::sqrt (power / 2.0);
                for (int i = 0; i < ne; ++i) if (side * std::sin (vAz[eIdx[i]]) > 0.0) p.g[eIdx[i]] = ewg;
            }
        }

        // The 8 reverb lines of an Fdn8: stereo uses the classic pair, the
        // other layouts give every speaker its own lines (fully enveloping).
        void reverb (Bus& b, const double o[8], double stereoL, double stereoR) const
        {
            if (stereo()) { b.v[0] += stereoL; b.v[1] += stereoR; return; }
            int idx[MaxV], k = 0;
            for (int i = 0; i < nh; ++i)
                if (! (outMode != OutMode::binaural && std::abs (vAz[hIdx[i]]) < 0.01)) idx[k++] = hIdx[i];   // no reverb in the centre speaker
            for (int l = 0; l < 8; ++l) b.v[idx[l % k]] += o[l] * 0.565;
        }

        // Renders the bus to output channels (order: L R C LFE Ls Rs Lsr Rsr).
        inline void render (const Bus& b, double* out)
        {
            for (int i = 0; i < MaxOut; ++i) out[i] = 0.0;
            if (outMode == OutMode::binaural)
            {
                double L = 0.0, R = 0.0;
                for (int v = 0; v < nv; ++v)
                {
                    ring[(size_t) v].push (b.v[v]);
                    const double xl = ring[(size_t) v].read (dL[v]);
                    const double xr = ring[(size_t) v].read (dR[v]);
                    L += ear[(size_t) v][2].process (ear[(size_t) v][1].process (ear[(size_t) v][0].process (xl))) * gLe[v];
                    R += ear[(size_t) v][5].process (ear[(size_t) v][4].process (ear[(size_t) v][3].process (xr))) * gRe[v];
                }
                out[0] = L * 0.7071 + b.dryL;
                out[1] = R * 0.7071 + b.dryR;
                return;
            }
            for (int v = 0; v < nv; ++v) out[vOut[v]] += b.v[v];
            out[0] += b.dryL;
            out[1] += b.dryR;
            if (! stereo())
                out[3] = lfeB.process (lfeA.process (b.sum())) * lfe * 0.5;
        }

    private:
        void setV (int i, double azDeg, double elDeg, int outIdx)
        {
            vAz[i] = azDeg * pi / 180.0;
            vEl[i] = elDeg * pi / 180.0;
            vOut[i] = outIdx < 0 ? 0 : outIdx;
            if (elDeg > 1.0) eIdx[ne++] = i; else hIdx[nh++] = i;
        }

        void sortRings()
        {
            auto sortRing = [this] (int* idx, double* azs, int n)
            {
                std::sort (idx, idx + n, [this] (int a, int b) { return vAz[a] < vAz[b]; });
                for (int i = 0; i < n; ++i) azs[i] = vAz[idx[i]];
            };
            sortRing (hIdx, hAzS, nh);
            sortRing (eIdx, eAzS, ne);
        }

        // Equal-power panning between the two neighbouring speakers of a ring.
        static void pairPan (Pan& p, const int* idx, const double* azs, int n, double az, double gain)
        {
            if (n <= 0) return;
            if (n == 1) { p.g[idx[0]] += gain; return; }
            az = wrapPi (az);
            int a = n - 1, b = 0;
            for (int i = 0; i < n - 1; ++i)
                if (az >= azs[i] && az < azs[i + 1]) { a = i; b = i + 1; break; }
            double span = azs[b] - azs[a];
            double d = az - azs[a];
            if (span <= 0.0) span += twoPi;
            if (d < 0.0) d += twoPi;
            const double f = clampd (d / span, 0.0, 1.0);
            p.g[idx[a]] += std::cos (f * pi * 0.5) * gain;
            p.g[idx[b]] += std::sin (f * pi * 0.5) * gain;
        }

        // Parametric head model for each virtual speaker.
        void buildHeadModel()
        {
            for (int v = 0; v < nv; ++v)
            {
                const double az = vAz[v], el = vEl[v];
                const double lat = std::asin (clampd (std::sin (az) * std::cos (el), -1.0, 1.0));   // + = right
                const double itd = 0.0875 / 343.0 * (std::abs (lat) + std::sin (std::abs (lat))) * sr;
                dL[v] = lat > 0.0 ? itd : 0.0;
                dR[v] = lat < 0.0 ? itd : 0.0;
                const double fb = std::cos (az) * std::cos (el);
                const double front = std::max (0.0, fb), rear = std::max (0.0, -fb);
                for (int e = 0; e < 2; ++e)
                {
                    const double side = e == 0 ? -1.0 : 1.0;
                    const double s = std::sin (lat) * side;   // > 0: this ear faces the source
                    auto* f = &ear[(size_t) v][(size_t) (e * 3)];
                    if (s >= 0.0) f[0].highShelf (sr, 2000.0, 2.0 * s);
                    else          f[0].highShelf (sr, 1500.0, -8.0 * -s);
                    f[1].highShelf (sr, 3800.0, 1.5 * front - 4.5 * rear);
                    if (el > 0.1) f[2].peaking (sr, 8000.0, 1.4, 4.0);
                    else          f[2].peaking (sr, 7200.0, 3.0, -4.0 - 2.0 * front);
                    const double g = s >= 0.0 ? 1.0 : 1.0 - 0.2 * -s;
                    if (e == 0) gLe[v] = g; else gRe[v] = g;
                }
            }
        }

        double sr = 48000.0, lfe = 0.0;
        OutMode outMode = OutMode::stereo;
        int nv = 2, nh = 0, ne = 0;
        double vAz[MaxV] = {}, vEl[MaxV] = {};
        int vOut[MaxV] = {};
        int hIdx[MaxV] = {}, eIdx[MaxV] = {};
        double hAzS[MaxV] = {}, eAzS[MaxV] = {};
        std::array<Ring, MaxV> ring;
        std::array<std::array<Biquad, 6>, MaxV> ear;
        double dL[MaxV] = {}, dR[MaxV] = {}, gLe[MaxV] = {}, gRe[MaxV] = {};
        Lp1 lfeA, lfeB;
    };
}
