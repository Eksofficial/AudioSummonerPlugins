#pragma once

// Coven's Master: Match (the stack as loud as its layers were before Coven, by one steady gain), Glue (a bus compressor)
// and the listen key. Plain C++, no allocation or locks after prepare().
//
// Every layer publishes, beside its raw mean frame, four K-weighted frames: its input and its output (before Output and
// Make-up, which are the user's own level moves), both folded to the left and right side and both on the output's clock.
// The Master reads them kLag frames back, finds where each layer sits in the bus's time (one FFT correlation a layer,
// a few passes a frame), then the mixer's fader and pan for each layer: the least squares fit of the bus on the
// layers' outputs, a side at a time. The gain wanted is loudness (sum of g x input) - loudness (sum of g x output).

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include "CovenAnalysis.h"
#include "CovenLink.h"

namespace cov
{
    // BS.1770 K weighting for one channel at any rate (float in, double inside)
    struct KFilter
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, c1 = 0, c2 = 0, z1 = 0, z2 = 0, y1 = 0, y2 = 0;
        void prepare (double sr)
        {
            const double pi = 3.14159265358979323846;
            {
                const double k = std::tan (pi * 1681.974450955533 / sr), q = 0.7071752369554196, vh = std::pow (10.0, 3.999843853973347 / 20.0), vb = std::pow (vh, 0.4996667741545416), d = 1 + k / q + k * k;
                b0 = (vh + vb * k / q + k * k) / d; b1 = 2 * (k * k - vh) / d; b2 = (vh - vb * k / q + k * k) / d; a1 = 2 * (k * k - 1) / d; a2 = (1 - k / q + k * k) / d;
            }
            {
                const double k = std::tan (pi * 38.13547087602444 / sr), q = 0.5003270373238773, d = 1 + k / q + k * k;
                c1 = 2 * (k * k - 1) / d; c2 = (1 - k / q + k * k) / d;
            }
            reset();
        }
        void reset() { z1 = z2 = y1 = y2 = 0; }
        inline double run (double x)
        {
            const double s = b0 * x + z1; z1 = b1 * x - a1 * s + z2; z2 = b2 * x - a2 * s;
            const double h = s + y1; y1 = -2 * s - c1 * h + y2; y2 = s - c2 * h;
            return h;
        }
    };
    // the way back from K weighting (over about 8 Hz), to read true peaks from weighted frames
    struct UnKFilter
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, c1 = 0, c2 = 0, p1 = 0, p2 = 0, z1 = 0, z2 = 0, y1 = 0, y2 = 0;
        void prepare (double sr)
        {
            KFilter k; k.prepare (sr); b0 = 1 / k.b0; b1 = k.a1 / k.b0; b2 = k.a2 / k.b0; a1 = k.b1 / k.b0; a2 = k.b2 / k.b0;
            const double r = std::exp (-2 * 3.14159265358979323846 * 8.0 / sr); c1 = k.c1; c2 = k.c2; p1 = -2 * r; p2 = r * r; z1 = z2 = y1 = y2 = 0;
        }
        inline double run (double x)
        {
            const double s = b0 * x + z1; z1 = b1 * x - a1 * s + z2; z2 = b2 * x - a2 * s;
            const double h = s + y1; y1 = c1 * s - p1 * h + y2; y2 = c2 * s - p2 * h;
            return h;
        }
    };
    // the left and the right side of a layout (centre and rears at -3 dB, no LFE)
    inline void foldSides (const double* y, int nch, double& l, double& r)
    {
        if (nch <= 1) { l = r = y[0]; return; }
        l = y[0]; r = y[1];
        if (nch > 2)
        {
            const double k = 0.70710678;
            l += k * y[2] + k * y[4]; r += k * y[2] + k * y[5];
            if (nch > 6) { l += k * y[6]; r += k * y[7]; }
        }
    }

    enum MatchState { mtOff, mtListening, mtHolding, mtNoLayers, mtLost, mtChanged, mtOther };

    // What the Master keeps through a restart and in the session
    struct MasterMemory { double trimDb = 0, matchDb = 0, glueDb = 0, refDb = -18, heard = 0; bool valid = false; };

    class MasterFit
    {
    public:
        static constexpr int kN = kMaxLayers;
        void prepare (double sampleRate, int frame)
        {
            sr = sampleRate; F = frame; H = 64 * F; N = H; W = 32 * F; lagMax = 24 * F;
            yL.assign ((size_t) H, 0.0f); yR = yL;
            for (int i = 0; i < kN; ++i) { for (auto& h : hist[i]) h.assign ((size_t) H, 0.0f); snap[i].assign ((size_t) N, 0.0f); }
            snapY.assign ((size_t) N, 0.0f); re.assign ((size_t) N, 0.0); im.assign ((size_t) N, 0.0);
            tc.assign ((size_t) (N / 2), 0.0); ts.assign ((size_t) (N / 2), 0.0); rev.assign ((size_t) N, 0);
            for (int i = 0; i < N / 2; ++i) { tc[(size_t) i] = std::cos (2 * 3.14159265358979323846 * i / N); ts[(size_t) i] = -std::sin (2 * 3.14159265358979323846 * i / N); }
            int bits = 0; while ((1 << bits) < N) ++bits;
            for (int i = 0; i < N; ++i) { int r = 0; for (int k = 0; k < bits; ++k) if (i & (1 << k)) r |= 1 << (bits - 1 - k); rev[(size_t) i] = r; }
            tmp.assign ((size_t) (4 * F), 0.0f);
            for (auto& u : un) u.prepare (sr);
            reset();
        }
        void reset()
        {
            std::fill (yL.begin(), yL.end(), 0.0f); std::fill (yR.begin(), yR.end(), 0.0f);
            for (auto& l : hist) for (auto& h : l) std::fill (h.begin(), h.end(), 0.0f);
            for (auto& s : slot) s = -1;
            for (auto& q : gen) q = 0;
            nLay = 0; wp = 0; filled = 0;
            for (auto& s : pc) s = Seen{};
            newSet();
        }
        void newSet() { armed = gapSeen = false; waited = 0; recentP = 0; pkR = pkP = 0; need = cntA * F / sr > 0.6 ? 3.0 : 0.6; search = 0; again = 0; lagsKnown = false; tries = 0; cntA = 0; clear (A); candidate (false); std::memset (g, 0, sizeof (g)); shortE = shortY = 0; base = 0; }

        // one analysis frame: the bus (K-weighted sides, tag a) and every layer's frames of the same tag. frozen: read, but learn nothing.
        void frame (int self, int group, int srHz, long long a, const float* bl, const float* br, bool frozen)
        {
            gatherSet (self, group, srHz);
            state = nLay == 0 ? mtNoLayers : mtListening;
            double ye = 0;
            for (int i = 0; i < F; ++i) { yL[(size_t) (wp + i)] = bl[i]; yR[(size_t) (wp + i)] = br[i]; ye += (double) bl[i] * bl[i] + (double) br[i] * br[i]; }
            bool whole = true, ready = true;
            for (int k = 0; k < nLay; ++k)
            {
                const bool ok = link::readFour (slot[k], a, F, tmp.data());
                whole = whole && ok;
                for (int q = 0; q < 4; ++q) { if (ok) std::memcpy (&hist[k][q][(size_t) wp], &tmp[(size_t) (q * F)], sizeof (float) * (size_t) F); else std::fill_n (&hist[k][q][(size_t) wp], F, 0.0f); }
                ready = ready && link::registry().slot[slot[k]].settled.load (std::memory_order_relaxed) != 0;
            }
            wp = (wp + F) & (H - 1); filled = std::min (filled + 1, 64);
            ye /= F; recentY = std::max (ye, recentY * (1 - F / sr / 4.0)); active = ye > 1e-9;
            if (nLay == 0 || frozen) return;
            findLags (ye);
            if (! lagsKnown) { if (tries >= 4) state = mtLost; return; }
            // it starts with a whole hit, never in the middle of one (a sound without gaps: after 1.5 s of it)
            if (! ready || ! whole) { if (cntA == 0) { armed = gapSeen = false; waited = 0; } }
            else if (! armed) { const bool low = ! active || ye < 0.0631 * recentY; if (low) gapSeen = true; else if (gapSeen || ++waited * F / sr > 1.5) armed = true; }
            if (! active || ! whole || ! ready || ! armed) { state = changed ? mtChanged : (cntA > 0 ? mtHolding : mtListening); return; }
            accumulate();
        }
        bool wanted() const { return cntA * F / sr >= need; }   // enough heard (a set of layers that changed: longer, it may be a solo)
        double wantDb = 0, loudIn = -120, loudOut = -120, peakRatio = 1.0;   // the gain wanted; loudness of the layers at the mixer's faders and of the stack (LUFS)
        int state = mtNoLayers; bool active = false;
        int layers() const { return nLay; }
        int slotOf (int i) const { return slot[i]; }
        uint32_t heardMask() const { uint32_t m = 0; if (lagsKnown && cntA > 0) for (int i = 0; i < nLay; ++i) if (audible (g, i)) m |= 1u << slot[i]; return m; }
        double misfit() const { return base; }

    private:
        struct Cov { double oo[2][kN][kN], rr[2][kN][kN], oy[2][kN], yy[2]; };
        struct Seen { long long serial = -1; int idle = 1 << 20; };
        static void clear (Cov& c) { std::memset (&c, 0, sizeof (c)); }
        static void mix (Cov& c, const Cov& f, double a, int n)
        {
            for (int s = 0; s < 2; ++s)
            {
                for (int i = 0; i < n; ++i) { for (int j = 0; j <= i; ++j) { c.oo[s][i][j] += (f.oo[s][i][j] - c.oo[s][i][j]) * a; c.rr[s][i][j] += (f.rr[s][i][j] - c.rr[s][i][j]) * a; } c.oy[s][i] += (f.oy[s][i] - c.oy[s][i]) * a; }
                c.yy[s] += (f.yy[s] - c.yy[s]) * a;
            }
        }
        void candidate (bool on) { changed = on; cntB = 0; clear (B); }

        void gatherSet (int self, int group, int srHz)
        {
            int s2[kN], n = 0; uint32_t g2[kN]; auto& r = link::registry();
            for (int j = 0; j < link::kSlots; ++j)
            {
                const auto& s = r.slot[j]; auto& c = pc[j];
                if (j == self || s.used.load (std::memory_order_acquire) != 1) { c = Seen{}; continue; }
                const long long ser = s.serial.load (std::memory_order_acquire);
                if (ser != c.serial) { c.serial = ser; c.idle = 0; } else if (c.idle < (1 << 20)) ++c.idle;
                if (s.group.load (std::memory_order_relaxed) != group || s.master.load (std::memory_order_relaxed) != 0 || s.frameSize.load (std::memory_order_relaxed) != F || s.srHz.load (std::memory_order_relaxed) != srHz) continue;
                if (c.idle > link::kStaleFrames || ser <= 0 || n >= kN) continue;
                s2[n] = j; g2[n] = s.gen.load (std::memory_order_relaxed); ++n;
            }
            bool same = n == nLay; for (int i = 0; same && i < n; ++i) same = s2[i] == slot[i] && g2[i] == gen[i];
            if (same) return;
            nLay = n; for (int i = 0; i < n; ++i) { slot[i] = s2[i]; gen[i] = g2[i]; for (auto& h : hist[i]) std::fill (h.begin(), h.end(), 0.0f); }
            filled = 0; newSet();
        }

        //---- where each layer sits in the bus's time: lag = samples the bus is behind the layer's own output (- 8 F .. + 16 F)
        void findLags (double ye)
        {
            if (lagsKnown) return;
            if (search == 0)
            {
                // wait until the bus window (its newest quarter to its oldest) holds a good part of a hit
                if (tries >= 4 && ++rest < (int) (0.5 * sr / F)) return;
                double win = 0; const int e = wp - 8 * F; for (int i = 1; i <= W; i += 4) { const double v = yL[(size_t) ((e - i) & (H - 1))] + yR[(size_t) ((e - i) & (H - 1))]; win += v * v; }
                win *= 4.0 / W;
                (void) ye;
                // (the hit's first part in the window and already falling; in a sound that never falls, after a second of it)
                double tail = 0; for (int i = 1; i <= 8 * F; i += 4) { const double v = yL[(size_t) ((e - i) & (H - 1))] + yR[(size_t) ((e - i) & (H - 1))]; tail += v * v; }
                tail *= 4.0 / (8 * F);
                if (filled < 48 || win < 1e-9 || win < 0.03 * recentY) { steadyFor = 0; return; }
                if (tail > 0.5 * win && ++steadyFor * F / sr < 1.0) return;
                steadyFor = 0;
                double p1 = 0; for (int i = 0; i < N; ++i) { snapY[(size_t) i] = 0.0f; }
                // time runs up to T = wp: the layers up to T, the bus window ends at T - 8 F so that a bus ahead of the layers is found too
                for (int i = 0; i < W; ++i)
                {
                    const int t = wp - 8 * F - W + i; const double v = yL[(size_t) (t & (H - 1))] + yR[(size_t) (t & (H - 1))];
                    snapY[(size_t) (N - 8 * F - W + i)] = (float) (i == 0 ? 0.0 : v - p1); p1 = v;
                }
                for (int k = 0; k < nLay; ++k)
                {
                    double p = 0; for (int i = 0; i < N; ++i) { const size_t t = (size_t) ((wp + i) & (H - 1)); const double v = (double) hist[k][2][t] + hist[k][3][t]; snap[k][(size_t) i] = i == 0 ? 0.0f : (float) (v - p); p = v; }
                }
                for (int k = 0; k < nLay; ++k) placed[k] = false;
                search = 1; lay = 0; stage = 0; left = nLay; strongest = 0;
                return;
            }
            for (int pass = 0; pass < 4; ++pass)
            {
                if (step())
                {
                    do ++lay; while (lay < nLay && placed[lay]);
                    stage = 0;
                    if (lay >= nLay) nextRound();
                    return;
                }
            }
        }
        bool step()     // one FFT pass (or a copy); true when the layer is done
        {
            int bits = 0; while ((1 << bits) < N) ++bits;
            if (stage == 0) { for (int i = 0; i < N; ++i) { const size_t r = (size_t) rev[(size_t) i]; re[r] = snap[lay][(size_t) i]; im[r] = snapY[(size_t) i]; } ++stage; return false; }
            if (stage <= bits) { butterflies (1 << stage); ++stage; return false; }
            if (stage == bits + 1)
            {   // cross spectrum conj (O) Y, loaded bit reversed (conjugated, so that the second forward transform is an inverse)
                // every bin counts by its phase alone, so a layer is found by the bins it leads, however loud another one is
                auto& xr = re; auto& xi = im; double mo = 0, my = 0;
                auto split = [&] (int k, double& Or, double& Oi, double& Yr, double& Yi)
                { const int m = (N - k) & (N - 1); const double ar = xr[(size_t) k], ai = xi[(size_t) k], br = xr[(size_t) m], bi = xi[(size_t) m]; Or = 0.5 * (ar + br); Oi = 0.5 * (ai - bi); Yr = 0.5 * (ai + bi); Yi = -0.5 * (ar - br); };
                double Or, Oi, Yr, Yi;
                for (int k = 1; k < N / 2; ++k) { split (k, Or, Oi, Yr, Yi); mo = std::max (mo, Or * Or + Oi * Oi); my = std::max (my, Yr * Yr + Yi * Yi); }
                bins = 0;
                for (int k = 1; k < N / 2; ++k)
                {
                    split (k, Or, Oi, Yr, Yi); const int m = N - k; const double eo = Or * Or + Oi * Oi, ey = Yr * Yr + Yi * Yi;
                    double cr = Or * Yr + Oi * Yi, ci = Or * Yi - Oi * Yr;
                    if (eo > 1e-5 * mo && ey > 1e-6 * my && ey > 1e-20) { const double w = 1.0 / std::sqrt (eo * ey); cr *= w; ci *= w; ++bins; } else cr = ci = 0;
                    xr[(size_t) k] = cr; xi[(size_t) k] = -ci; xr[(size_t) m] = cr; xi[(size_t) m] = ci;
                }
                xr[0] = xi[0] = xr[(size_t) (N / 2)] = xi[(size_t) (N / 2)] = 0;
                for (int i = 0; i < N; ++i) { const int r = rev[(size_t) i]; if (r > i) { std::swap (re[(size_t) i], re[(size_t) r]); std::swap (im[(size_t) i], im[(size_t) r]); } }
                ++stage; return false;
            }
            if (stage <= 2 * bits + 1) { butterflies (1 << (stage - bits - 1)); ++stage; return false; }
            double best = 0; int bl = 0;
            for (int l = -8 * F; l < 16 * F; ++l) { const double c = std::abs (re[(size_t) (l & (N - 1))]); if (c > best) { best = c; bl = l; } }
            lag[lay] = bl; qual[lay] = bins > 0 ? best / (2.0 * bins) : 0.0; sure[lay] = std::max (0.06, 6.0 / std::sqrt (2.0 * std::max (1, bins)));
            return true;
        }
        void butterflies (int len)
        {
            const int half = len >> 1, st = N / len;
            for (int s0 = 0; s0 < N; s0 += len)
                for (int k = 0; k < half; ++k)
                {
                    const double wr = tc[(size_t) (k * st)], wi = ts[(size_t) (k * st)]; const size_t a = (size_t) (s0 + k), c = a + (size_t) half;
                    const double xr = re[c] * wr - im[c] * wi, xi = re[c] * wi + im[c] * wr;
                    re[c] = re[a] - xr; im[c] = im[a] - xi; re[a] += xr; im[a] += xi;
                }
        }
        // the strongest layer of the round has its place; it is taken out of the bus's window and the rest are looked for in what is left
        void nextRound()
        {
            auto margin = [this] (int i) { return qual[i] / sure[i]; };
            int b = -1; for (int i = 0; i < nLay; ++i) if (! placed[i] && (b < 0 || margin (i) > margin (b))) b = i;
            if (left == nLay)
            {
                if (margin (b) < 1) { search = 0; ++tries; rest = 0; return; }
                strongest = b;
            }
            if (margin (b) < 1) { for (int i = 0; i < nLay; ++i) if (! placed[i]) { lag[i] = lag[strongest]; placed[i] = true; } left = 0; }     // too quiet in the bus to place: where the clearest is
            else
            {
                placed[b] = true; --left;
                double oy = 0, oo = 1e-20; for (int i = N - 8 * F - W; i < N - 8 * F; ++i) { const int u = i - lag[b]; if (u >= 0 && u < N) { oy += (double) snap[b][(size_t) u] * snapY[(size_t) i]; oo += (double) snap[b][(size_t) u] * snap[b][(size_t) u]; } }
                const float k = (float) (oy / oo);
                for (int i = N - 8 * F - W; i < N - 8 * F; ++i) { const int u = i - lag[b]; if (u >= 0 && u < N) snapY[(size_t) i] -= k * snap[b][(size_t) u]; }
            }
            if (left > 0) { search = 1; lay = 0; while (placed[lay]) ++lay; stage = 0; return; }
            search = 0; lagsKnown = true; tries = 0; cntA = 0; armed = gapSeen = false; waited = 0; clear (A); candidate (false);
        }

        //---- the fit
        void accumulate()
        {
            Cov f; clear (f); double pr = 0, po = 0;      // (peaks of the layers' sum before and after Coven)
            const int n = nLay, e = wp - 9 * F, m = H - 1;    // the bus frame that ends 8 F ago
            for (int i = 0; i < F; ++i)
            {
                double o[kN], r[kN];
                for (int s = 0; s < 2; ++s)
                {
                    const double y = (s ? yR : yL)[(size_t) ((e + i) & m)];
                    for (int k = 0; k < n; ++k) { const size_t t = (size_t) ((e + i - lag[k]) & m); r[k] = hist[k][s][t]; o[k] = hist[k][2 + s][t]; }
                    for (int k = 0; k < n; ++k) { for (int j = 0; j <= k; ++j) { f.oo[s][k][j] += o[k] * o[j]; f.rr[s][k][j] += r[k] * r[j]; } f.oy[s][k] += o[k] * y; }
                    f.yy[s] += y * y;
                    double a = 0, b = 0; for (int k = 0; k < n; ++k) { a += g[s][k] * r[k]; b += g[s][k] * o[k]; } pr = std::max (pr, std::abs (un[s].run (a))); po = std::max (po, std::abs (un[2 + s].run (b)));
                }
            }
            for (int s = 0; s < 2; ++s) { f.yy[s] /= F; for (int k = 0; k < n; ++k) { f.oy[s][k] /= F; for (int j = 0; j <= k; ++j) { f.oo[s][k][j] /= F; f.rr[s][k][j] /= F; } } }
            const double fr = F / sr;

            // a layer that had not sounded yet comes in: begin again with it
            for (int k = 0; k < n && cntA > 0 && ! changed; ++k)
            {
                double tot = 0; for (int j = 0; j < n; ++j) tot += f.oo[0][j][j] + f.oo[1][j][j];
                if (A.oo[0][k][k] + A.oo[1][k][k] < 1e-4 * (f.oo[0][k][k] + f.oo[1][k][k]) && f.oo[0][k][k] + f.oo[1][k][k] > 1e-3 * tot) { cntA = 0; clear (A); shortE = shortY = 0; }
            }

            // does the bus still look like the mix that was found? (a mute, a solo, a fader moved)
            if (cntA * fr > 0.4)
            {
                const double a = 1 - std::exp (-fr / 0.25), res = residual (f, g), yy = f.yy[0] + f.yy[1], pred = quad (f.oo, g);
                recentP = std::max (pred, recentP * (1 - fr / 4.0));
                if (pred > 0.01 * recentP) { shortE += (res - shortE) * a; shortY += (std::max (yy, pred) - shortY) * a; }      // (only where the layers sound: what else is on the bus is no change)
                const double lim = std::min (0.9, 2.5 * base + 0.06), ratio = shortY > 1e-12 ? shortE / shortY : 0.0;
                if (! changed && ratio > lim) candidate (true);
                else if (changed && ratio < 0.6 * lim) candidate (false);
            }
            if (changed)
            {
                ++cntB; mix (B, f, 1.0 / std::min (cntB, (int) (3.0 / fr)), n);
                state = mtChanged;
                double gb[2][kN]; solve (B, gb);
                bool sameSet = true; for (int i = 0; i < n; ++i) sameSet = sameSet && audible (g, i) == audible (gb, i);
                if (cntB * fr < (sameSet ? 1.5 : 6.0)) return;        // a mute or solo: hold for a good while; a fader: follow soon
                A = B; cntA = cntB; std::memcpy (g, gb, sizeof (g)); candidate (false); shortE = shortY = 0;
            }
            else { ++cntA; mix (A, f, 1.0 / std::min (cntA, (int) (8.0 / fr)), n); solve (A, g); }
            const double yy = A.yy[0] + A.yy[1]; base = yy > 1e-15 ? std::clamp (residual (A, g) / yy, 0.0, 1.0) : 1.0;
            const double in = quad (A.rr, g), out = quad (A.oo, g);
            if (in > 1e-12 && out > 1e-12)
            {
                wantDb = std::round (std::clamp (10 * std::log10 (in / out), -12.0, 12.0) * 100.0) / 100.0;    // (rounded: the order of the slots does not show)
                loudOut = -0.691 + 10 * std::log10 (yy); loudIn = loudOut + wantDb;
            }
            if (cntA * fr < 0.1) pr = po = 0;      // (the filters start)
            const double pd = std::pow (10.0, -0.2 * fr / 20.0); pkR = std::max (pr, pkR * pd); pkP = std::max (po, pkP * pd);
            if (pkR > 1e-6 && pkP > 1e-6) peakRatio = std::clamp (pkR / pkP, 0.25, 4.0);
            state = mtHolding;
            // most of the bus is not explained by the layers where they were found: look for them once more, in another hit
            if (base > 0.35 && cntA * fr > 3.0 && again < 3) { ++again; lagsKnown = false; search = 0; need = 1.5; }
        }
        double quad (const double (&M)[2][kN][kN], const double (&x)[2][kN]) const
        {
            double q = 0; for (int s = 0; s < 2; ++s) for (int i = 0; i < nLay; ++i) for (int j = 0; j <= i; ++j) q += (i == j ? 1.0 : 2.0) * x[s][i] * x[s][j] * M[s][i][j]; return q;
        }
        double residual (const Cov& c, const double (&x)[2][kN]) const
        {
            double q = quad (c.oo, x); for (int s = 0; s < 2; ++s) { q += c.yy[s]; for (int i = 0; i < nLay; ++i) q -= 2 * x[s][i] * c.oy[s][i]; } return std::max (0.0, q);
        }
        bool audible (const double (&x)[2][kN], int i) const { return std::max (std::abs (x[0][i]), std::abs (x[1][i])) > 0.03; }
        void solve (const Cov& c, double (&x)[2][kN]) const
        {
            const int n = nLay;
            for (int s = 0; s < 2; ++s)
            {
                double M[kN][kN + 1], tr = 0; for (int i = 0; i < n; ++i) tr = std::max (tr, c.oo[s][i][i]);
                bool dead[kN];
                for (int i = 0; i < n; ++i)
                {
                    dead[i] = c.oo[s][i][i] <= 1e-7 * tr || c.oo[s][i][i] < 1e-14;
                    for (int j = 0; j < n; ++j) M[i][j] = c.oo[s][std::max (i, j)][std::min (i, j)];
                    M[i][n] = c.oy[s][i]; M[i][i] = M[i][i] * (1 + 1e-5) + 1e-15;
                }
                for (int i = 0; i < n; ++i) if (dead[i]) { for (int j = 0; j <= n; ++j) { M[i][j] = 0; if (j < n) M[j][i] = 0; } M[i][i] = 1; }
                for (int i = 0; i < n; ++i)
                {
                    int p = i; for (int r = i + 1; r < n; ++r) if (std::abs (M[r][i]) > std::abs (M[p][i])) p = r;
                    if (p != i) for (int j = 0; j <= n; ++j) std::swap (M[i][j], M[p][j]);
                    const double d = M[i][i]; if (std::abs (d) < 1e-300) { M[i][n] = 0; continue; }
                    for (int r = 0; r < n; ++r) if (r != i) { const double q = M[r][i] / d; if (q != 0.0) for (int j = i; j <= n; ++j) M[r][j] -= q * M[i][j]; }
                }
                for (int i = 0; i < n; ++i) { const double v = std::abs (M[i][i]) < 1e-300 ? 0.0 : M[i][n] / M[i][i]; x[s][i] = std::isfinite (v) ? std::clamp (v, -16.0, 16.0) : 0.0; }
            }
        }

        double sr = 48000; int F = 256, H = 16384, N = 16384, W = 8192, lagMax = 6144;
        std::vector<float> yL, yR, hist[kN][4], snap[kN], snapY, tmp; std::vector<double> re, im, tc, ts; std::vector<int> rev;
        int slot[kN]; uint32_t gen[kN]; int nLay = 0, wp = 0, filled = 0; Seen pc[link::kSlots];
        int search = 0, lay = 0, stage = 0, tries = 0, rest = 0; bool lagsKnown = false; int lag[kN] = {}; double qual[kN] = {}, sure[kN] = {}; bool placed[kN] = {}; int left = 0, strongest = 0, again = 0, bins = 0, steadyFor = 0; double recentY = 0;
        Cov A, B; int cntA = 0, cntB = 0; double need = 0.6, recentP = 0; bool changed = false, armed = false, gapSeen = false; int waited = 0; double g[2][kN] = {}, shortE = 0, shortY = 0, base = 0, pkR = 0, pkP = 0; UnKFilter un[4];
    };

    //==========================================================================
    // The gains in the audio path: Match, the glue, its make-up, the peak rule. Works on the (delayed) channels.
    class MasterChain
    {
    public:
        MasterMemory mem;
        void prepare (double sampleRate)
        {
            sr = sampleRate; for (auto& k : kf) k.prepare (sr);
            detC = 1 - std::exp (-1 / (0.005 * sr)); slowUp = 1 - std::exp (-1 / (0.3 * sr)); slowDn = 1 - std::exp (-1 / (0.5 * sr)); gC = 1 - std::exp (-1 / (0.010 * sr));
            hpA = std::exp (-2 * 3.14159265358979323846 * 90.0 / sr);
            reset();
        }
        void reset()
        {
            for (auto& k : kf) k.reset();
            for (int c = 0; c < 8; ++c) hx[c] = hy[c] = hx2[c] = hy2[c] = 0;
            env = gr = slow = 0; block = 0; ePre = ePost = eBus = 0; pkBlk = 0; recent = 0; accPre = accPost = 0; accN = 0; refN = 0; refE = refSum = refA = refB = 0; pkBus = pkOut = pkG = pkO = pkGl = 0; byp = 0; haveWant = false; want = 0; free = 0; easy = 0; grMax = grView = 0;
            M = mem.valid ? mem.matchDb : 0; G = mem.valid ? mem.glueDb : 0; ref = mem.valid ? mem.refDb : -18; heard = mem.valid ? mem.heard : 0; moveM = moveG = moveT = false; trim = mem.valid ? mem.trimDb : 0;
            snapNow = true; lin = 1; on = false; sinceGap = 0;
        }
        void recall() { reset(); }                       // the memory just came: start from it
        void setParams (bool matchOn, double glue01, double attackMs)
        {
            if (glue01 != glue) { if (havePars) { accPre = accPost = 0; accN = 0; free = 2.0; } glue = glue01; }
            match = matchOn; attC = 1 - std::exp (-1 / (0.001 * attackMs * sr)); havePars = true;
        }
        bool busy() const { return match || glue > 0 || on; }

        // want: the match wanted by the fit (valid when haveWant); hold: nothing may move (a bounce, the listen key)
        void setWant (bool have, double db, double peakRatio, bool hold) { haveWant = have; want = db; pkRatioDb = 20 * std::log10 (peakRatio); holdAll = hold; }

        inline void process (double* y, int nch, bool bypassed)
        {
            // detector: the power of all speakers (no LFE) over 90 Hz
            double l, r; foldSides (y, nch, l, r);
            const double a = kf[0].run (l), b = kf[1].run (r); eBus += a * a + b * b;
            double pk = 0; for (int c = 0; c < nch; ++c) pk = std::max (pk, std::abs (y[c]));
            pkBlk = std::max (pkBlk, pk);
            double p = 0;
            const double mk = match ? mLin : 1.0;
            for (int c = 0; c < nch; ++c)
            {
                if (nch > 3 && c == 3) continue;
                const double h1 = hpA * (hy[c] + y[c] - hx[c]); hx[c] = y[c]; hy[c] = h1;
                const double h2 = hpA * (hy2[c] + h1 - hx2[c]); hx2[c] = h1; hy2[c] = h2; p += h2 * h2;
            }
            p *= mk * mk * (nch == 1 ? 2.0 : 1.0);
            env += (p - env) * detC;
            double t = 0;
            if (glue > 0)
            {
                const double thr = ref + 4.0 - 13.5 * glue, over = 10 * std::log10 (env + 1e-12) - thr, W = 10.0, sl = 0.5 * std::min (1.0, 0.4 + glue);
                t = over <= -W / 2 ? 0 : over < W / 2 ? sl * (over + W / 2) * (over + W / 2) / (2 * W) : sl * over;
            }
            slow += (t - slow) * (t > slow ? slowUp : slowDn);
            const double rel = 0.080 + 0.32 * std::min (1.0, slow / 3.0);
            gr += (t - gr) * (t > gr ? attC : 1.0 / (rel * sr));
            if (glue <= 0 && gr < 1e-6) gr = 0;
            grMax = std::max (grMax, gr);
            const double q = gr > 0 ? std::exp (-gr * 0.11512925464970229) : 1.0;
            const double k1 = kf[2].run (l * mk), k2 = kf[3].run (r * mk); ePre += k1 * k1 + k2 * k2; ePost += (k1 * k1 + k2 * k2) * q * q;
            pkGl = std::max (pkGl, pk * q);      // (after the glue, before any gain of this Master)
            refSum += env * 10 * std::log10 (env + 1e-12); refE += env;
            lin += (linT - lin) * gC; if (std::abs (lin - linT) < 1e-9) lin = linT;
            byp += ((bypassed ? 1.0 : 0.0) - byp) * gC; if (std::abs (byp - (bypassed ? 1.0 : 0.0)) < 1e-5) byp = bypassed ? 1.0 : 0.0;
            const double full = lin * q, k = byp == 0.0 ? full : full + (1.0 - full) * byp;
            if (k != 1.0) for (int c = 0; c < nch; ++c) y[c] *= k;
            pkO = std::max (pkO, pk * k);
            on = k != 1.0;
            if (++block >= 128) tick();
        }
        // view
        double totalDb() const { return shown; }
        double matchDb() const { return match ? M : 0.0; }
        double glueDb() const { return G; }
        double grDb() const { return grView; }
        double heldBack() const { return trim; }
        double busPeakDb() const { return 20 * std::log10 (pkBus + 1e-9); }
        double outPeakDb() const { return 20 * std::log10 (pkOut + 1e-9); }
        double heardSeconds() const { return heard; }
        double rawPeakDb() const { return busPeakDb() + (haveWant ? pkRatioDb : 0.0); }     // the layers' own sum, before Coven

    private:
        void tick()
        {
            const double dt = block / sr, e = eBus / block; block = 0; eBus = 0;
            recent = std::max (e, recent * std::exp (-dt / 3.0));
            const bool sound = e > 1e-9, gap = ! sound || e < recent * 0.0631;      // 12 dB under the recent peak
            if (sound)
            {
                heard += dt;
                // what the glue takes, and how loud the stack's loud part is for the detector: running means over the last 8 s of sound
                accN += dt; const double a = dt / std::min (accN, 8.0);
                accPre += (ePre - accPre) * a; accPost += (ePost - accPost) * a;
                refN += dt; const double ra = dt / std::min (refN, 8.0); refA += (refE - refA) * ra; refB += (refSum - refB) * ra;
                const double fall = std::pow (10.0, -0.2 * dt / 20.0);      // peaks are remembered: 0.2 dB a second of sound
                pkBus = std::max (pkBlk, pkBus * fall); pkOut = std::max (pkO, pkOut * fall); pkG = std::max (pkGl, pkG * fall);
            }
            grView = grMax; grMax = std::max (gr, grMax * 0.94);
            ePre = ePost = 0; pkBlk = pkO = pkGl = 0; refSum = refE = 0;
            if (! holdAll)
            {
                // in the gaps; in a sound without gaps, slowly after 2.5 s of it; for 2 s after the Glue dial moved, so that its loudness follows the hand
                free = std::max (0.0, free - dt); sinceGap = gap ? 0.0 : sinceGap + dt;
                const double step = dt * (gap ? 8.0 : (free > 0 ? 6.0 : (sinceGap > 2.5 ? (heard < 15.0 ? 1.0 : 0.5) : 0.0)));
                if (haveWant) glide (M, want, step, 0.3, moveM);
                const double gw = glue > 0 && accN > 0.15 && accPost > 1e-15 ? std::clamp (10 * std::log10 (accPre / accPost), 0.0, 3.0) : (glue > 0 ? G : 0.0);
                glide (G, gw, step, 0.25, moveG);
                if (refN > 0.5 && refA > 1e-14 && (gap || heard < 1.0)) { const double rw = refB / refA; if (std::abs (rw - ref) > 0.5) ref += std::clamp (rw - ref, -24 * dt, 24 * dt); }
                // the peak rule: together they do not lift the stack's peak over -1 dBFS. Where the layers' own sum already peaked over that
                // there is nothing left to protect: then up to 2 dB more than it did. (Before the layers are found, a remembered gain stands as it was.)
                const double raw = haveWant ? rawPeakDb() : busPeakDb();
                const double ceil = (raw <= -1.0 ? -1.0 : raw + std::min (2.0, 2.0 * (raw + 1.0))),
                             room = ceil - 20 * std::log10 (pkG + 1e-9), sum = (match ? M : 0.0) + G;
                const double tr = sum > 0 && pkG > 1e-6 ? std::max (0.0, sum - std::max (0.0, room)) : 0.0;
                // it holds back at once, and gives back only after 5 s of sound that never needed it: the peak of the layers' own sum is an estimate that
                // wanders by a dB or two, and the level must not wander with it. Before the layers are found, a remembered amount stands as it was.
                easy = tr < trim - 0.8 ? easy + (sound ? dt : 0.0) : 0.0;
                const bool stands = ! haveWant && mem.valid, dialled = free > 0;
                if (! stands && (gap || heard < 1.0) && (tr > trim || moveT || easy > 5.0 || dialled || sum <= 0)) { glide (trim, tr, 24 * dt, tr > trim ? 0.3 : 0.8, moveT); }
            }
            trim = std::min (trim, std::max (0.0, (match ? M : 0.0) + G));      // never more than there is to hold back
            shown = (match ? M : 0.0) + G - trim;
            linT = shown == 0.0 ? 1.0 : std::pow (10.0, shown / 20); mLin = std::pow (10.0, M / 20);
            if (snapNow) { lin = linT; snapNow = false; }
        }
        static void glide (double& v, double to, double step, double dead, bool& moving)
        {
            const double d = to - v; if (! moving && std::abs (d) <= dead) return;
            moving = true; v += std::clamp (d, -step, step); if (std::abs (to - v) < 0.02) { v = to; moving = false; }
        }
        double sr = 48000, detC = 0, attC = 0, slowUp = 0, slowDn = 0, gC = 0, hpA = 0, env = 0, gr = 0, slow = 0, glue = 0;
        double hx[8] = {}, hy[8] = {}, hx2[8] = {}, hy2[8] = {};
        KFilter kf[4]; int block = 0; double ePre = 0, ePost = 0, eBus = 0, recent = 0, accPre = 0, accPost = 0, accN = 0, refN = 0, refA = 0, refB = 0, refE = 0, refSum = 0;
        double pkBlk = 0, pkO = 0, pkGl = 0, pkBus = 0, pkOut = 0, pkG = 0, free = 0, grMax = 0, grView = 0, easy = 0;
        double M = 0, G = 0, ref = -18, heard = 0, trim = 0, shown = 0, want = 0, pkRatioDb = 0, lin = 1, linT = 1, mLin = 1, byp = 0; bool moveM = false, moveG = false, moveT = false; double sinceGap = 0; bool haveWant = false, holdAll = false, match = false, on = false, snapNow = true, havePars = false;
    public:
        MasterMemory now() const { MasterMemory m; m.matchDb = M; m.trimDb = trim; m.glueDb = G; m.refDb = ref; m.heard = heard; m.valid = heard > 0.5; return m; }
    };
}
