#pragma once

// Chisel Learn (plain C++, no JUCE): listen to a sound and place the six nodes and the compressor for it.
//   feed()  is called a few times a second with the live spectrum (LearnSpec columns, dB: SpecAnalyser's columns, finer and untilted) and the input level while
//           Learn is listening.
//   fit()   finds what stands out of the sound's average spectrum (against its own smooth shape: a straight line fitted one octave either way, leaving out
//           what sticks out, so a loud tone does not lift its neighbours' baseline and the top and bottom edges are not bent) and places a bell on each of the
//           six biggest things: Fix puts a bell the opposite way (cut a peak, fill a hole), Copy puts it the same way (another sound takes on this one's
//           character). Each thing gets one bell: its whole bump is taken out before the next look, and nothing within a sixth of an octave of a bell gets a
//           second one, so a tone is cut once (at most 10 dB, as the help says).
//           The compressor's threshold comes from the sound's level and its ratio from how peaky it is.

#include "SkSpectrum.h"
#include "ChiselDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <vector>

namespace rkn
{
    struct NodeFit { float f = 1000.0f, g = 0.0f, q = 1.0f; bool used = false; };
    struct HelperFit { float f = 1000.0f, q = 2.0f, cut = 0.0f; bool used = false; };
    struct Fit { NodeFit node[kNodes]; HelperFit helper[kHelpers]; int helpers = 0; float hp = 20.0f, threshold = -18.0f, ratio = 2.0f; int used = 0; bool ok = false; };

    class Learner
    {
    public:
        static constexpr int N = sk::SpecAnalyser::kCols;

        void reset() { pw.fill (0.0); frames = 0; ms = 0.0; peakDb = -120.0; seconds = 0.0; hist.clear(); }
        // dt: seconds since the last call
        void feed (const std::array<float, N>& cols, float level, double dt)
        {
            const double lvDb = 20.0 * std::log10 (std::max (1.0e-6, (double) level));
            if (lvDb < -60.0) return;                                      // silence teaches nothing
            for (int c = 0; c < N; ++c) pw[(size_t) c] += std::pow (10.0, (double) cols[(size_t) c] * 0.1);
            if (hist.size() < 6000)                                         // the frame's shape (its mean taken out), kept to see which bands stick out only some of the time
            {
                std::array<float, N> f {}; double m = 0.0; for (int c = 0; c < N; ++c) m += (double) cols[(size_t) c];
                m /= N; for (int c = 0; c < N; ++c) f[(size_t) c] = cols[(size_t) c] - (float) m;
                hist.push_back (f);
            }
            ++frames; ms += (double) level * level; peakDb = std::max (peakDb, lvDb); seconds += dt;
        }
        bool ready() const { return frames >= 8; }
        double heard() const { return seconds; }
        double rmsDb() const { return frames > 0 ? 10.0 * std::log10 (std::max (1.0e-12, ms / frames)) : -120.0; }

        Fit fit (bool copy, float amount) const
        {
            Fit out; if (! ready()) return out;
            std::array<double, N> avg {}, base {}, w {};
            for (int c = 0; c < N; ++c) avg[(size_t) c] = 10.0 * std::log10 (std::max (1.0e-12, pw[(size_t) c] / frames));
            baseline (avg, base);
            for (int c = 0; c < N; ++c) w[(size_t) c] = avg[(size_t) c] - base[(size_t) c];
            for (int pass = 0; pass < 2; ++pass)                           // a light smoothing: the spectrum is jagged
            {
                std::array<double, N> t = w;
                for (int c = 1; c < N - 1; ++c) w[(size_t) c] = 0.25 * t[(size_t) c - 1] + 0.5 * t[(size_t) c] + 0.25 * t[(size_t) c + 1];
            }
            const auto lo = [] { for (int c = 0; c < N; ++c) if (sk::SpecAnalyser::colHz (c) >= 45.0) return c; return 0; }();
            const auto hi = [] { for (int c = N - 1; c >= 0; --c) if (sk::SpecAnalyser::colHz (c) <= 16000.0) return c; return N - 1; }();
            NodeFit found[kNodes]; double bump[kNodes] = {}; int n = 0;
            for (; n < kNodes; ++n)
            {
                int best = -1; double bv = 0.0;
                for (int c = lo; c <= hi; ++c) if (std::abs (w[(size_t) c]) > std::abs (bv)) { bv = w[(size_t) c]; best = c; }
                if (best < 0 || std::abs (bv) < 2.0) break;
                const double half = std::abs (bv) * 0.5; int l = best, r = best;
                while (l > lo && std::abs (w[(size_t) l - 1]) >= half && (w[(size_t) l - 1] > 0) == (bv > 0)) --l;
                while (r < hi && std::abs (w[(size_t) r + 1]) >= half && (w[(size_t) r + 1] > 0) == (bv > 0)) ++r;
                const double bwOct = std::max (0.25, (double) (r - l + 1) / 20.0);
                const double q = std::clamp (1.4427 / bwOct, 0.5, 6.0);
                const double f = sk::SpecAnalyser::colHz (best);
                // this bump is taken: clear all of it (out to where it falls under 1 dB or turns over, and its skirt), so the next look finds something else
                int l2 = best, r2 = best;
                while (l2 > 0 && std::abs (w[(size_t) l2 - 1]) >= 1.0 && (w[(size_t) l2 - 1] > 0) == (bv > 0)) --l2;
                while (r2 < N - 1 && std::abs (w[(size_t) r2 + 1]) >= 1.0 && (w[(size_t) r2 + 1] > 0) == (bv > 0)) ++r2;
                for (int c = std::max (0, l2 - 1); c <= std::min (N - 1, r2 + 1); ++c) w[(size_t) c] = 0.0;
                bool sameBump = false;                                          // a sixth of an octave from a bell of the same sign: it is the same thing
                for (int k = 0; k < n; ++k) if ((found[k].g < 0) == ((copy ? bv : -bv) < 0) && std::abs (std::log2 (found[k].f / f)) < 1.0 / 6.0) sameBump = true;
                // 1.22.0: a smaller bump the other way within an octave of one already taken is that one's skirt (the dips beside a tone, or between a
                // square's harmonics), not a thing of its own: before, Fix put +6 dB "fills" on both sides of a tone it cut
                for (int k = 0; k < n; ++k) if ((found[k].g < 0) != ((copy ? bv : -bv) < 0) && std::abs (std::log2 (found[k].f / f)) < 1.0 && std::abs (bv) < bump[k]) sameBump = true;
                if (sameBump) { --n; continue; }
                bump[n] = std::abs (bv);
                double g = (copy ? bv : -bv) * (double) amount * 0.01;
                g = std::clamp (g, -10.0, 6.0);
                found[n] = { (float) f, (float) g, (float) q, true };
            }
            std::sort (found, found + n, [] (const NodeFit& a, const NodeFit& b) { return a.f < b.f; });
            static const float defF[kNodes] = { 90.0f, 250.0f, 1000.0f, 3500.0f, 7500.0f, 11000.0f };
            for (int k = 0; k < kNodes; ++k) { out.node[k] = k < n ? found[k] : NodeFit { defF[k], 0.0f, 1.0f, false }; }
            out.used = n;
            if (! copy) { fitHelpers (out, amount); capTogether (out); }
            // the high-pass: where the sound really begins
            double mx = -200.0; for (int c = lo; c <= hi; ++c) mx = std::max (mx, avg[(size_t) c]);
            out.hp = 20.0f;
            if (! copy) for (int c = lo; c <= hi; ++c) if (avg[(size_t) c] > mx - 40.0) { const double f = sk::SpecAnalyser::colHz (c); if (f > 45.0) out.hp = (float) std::min (f * 0.8, 120.0); break; }
            const double rms = rmsDb();
            out.threshold = (float) std::clamp (rms - 2.0, -40.0, -6.0);
            const double crest = peakDb - rms;
            out.ratio = crest > 20.0 ? 4.0f : crest > 14.0 ? 3.0f : crest > 9.0 ? 2.2f : 1.6f;
            out.ok = true;
            return out;
        }

        // The Fix layer (1.9.0): which bands stick out of the sound only SOME of the time (the 90th percentile of how far a band is above its own average shape),
        // where, how wide, and how deep a cut follows them. Steady bumps are the nodes' job (the average); these are the ones an average smears.
        void fitHelpers (Fit& out, float amount) const
        {
            const int M = (int) hist.size(); if (M < 20) return;
            const auto lo = [] { for (int c = 0; c < N; ++c) if (sk::SpecAnalyser::colHz (c) >= 60.0) return c; return 0; }();
            const auto hi = [] { for (int c = N - 1; c >= 0; --c) if (sk::SpecAnalyser::colHz (c) <= 14000.0) return c; return N - 1; }();
            std::array<double, N> mu {}, p90 {};
            for (int c = 0; c < N; ++c) { double a = 0.0; for (const auto& f : hist) a += f[(size_t) c]; mu[(size_t) c] = a / M; }
            std::vector<float> col ((size_t) M);
            for (int c = lo; c <= hi; ++c)
            {
                for (int i = 0; i < M; ++i) col[(size_t) i] = hist[(size_t) i][(size_t) c] - (float) mu[(size_t) c];
                const size_t k = (size_t) ((double) (M - 1) * 0.9);
                std::nth_element (col.begin(), col.begin() + (long) k, col.end());
                p90[(size_t) c] = col[k];
            }
            { std::array<double, N> t = p90; for (int c = lo + 1; c < hi; ++c) p90[(size_t) c] = 0.25 * t[(size_t) c - 1] + 0.5 * t[(size_t) c] + 0.25 * t[(size_t) c + 1]; }
            int n = 0;
            for (; n < kHelpers; ++n)
            {
                int best = -1; double bv = 2.5;                              // under 2.5 dB it is not worth a helper
                for (int c = lo; c <= hi; ++c) if (p90[(size_t) c] > bv) { bv = p90[(size_t) c]; best = c; }
                if (best < 0) break;
                const double half = bv * 0.5; int l = best, r = best;
                while (l > lo && p90[(size_t) l - 1] >= half) --l;
                while (r < hi && p90[(size_t) r + 1] >= half) ++r;
                const double bwOct = std::max (0.3, (double) (r - l + 1) / 20.0);
                out.helper[n] = { (float) sk::SpecAnalyser::colHz (best), (float) std::clamp (1.4427 / bwOct, 1.0, 8.0), (float) -std::clamp ((bv - 1.0) * 0.9 * (double) amount * 0.01, 0.0, 12.0), true };
                for (int c = std::max (lo, l - 1); c <= std::min (hi, r + 1); ++c) p90[(size_t) c] = 0.0;      // this one is taken: look for the next
            }
            out.helpers = n;
        }

        // 1.29.0: a node and the auto cuts near it add up, so a ring that comes and goes was cut twice (about 18 dB at one spot, and 10 of them while it was not
        // there). Together they take off at most 10 dB anywhere. The auto cut has the first word, since it works only while its spot sticks out: the node gives
        // way, and one with under 1 dB left is not placed.
        static void capTogether (Fit& f)
        {
            constexpr double most = 10.0;
            const auto at = [] (double hz, double g, double q, double x) { return magDb (peaking (48000.0, hz, g, q), x, 48000.0); };
            for (int pass = 0; pass < 2; ++pass)                                      // first the auto cuts among themselves, then the nodes with them
                for (int round = 0; round < 60; ++round)
                {
                    double worst = 0.05, wx = 0.0, give = 0.0;
                    for (double x = 45.0; x < 16000.0; x *= 1.02)
                    {
                        double nodes = 0.0, cuts = 0.0, down = 0.0;
                        for (const auto& h : f.helper) if (h.used) cuts += at (h.f, h.cut, h.q, x);
                        if (cuts > -0.05) continue;
                        if (pass == 1) for (const auto& n : f.node) if (n.used) { const double d = at (n.f, n.g, n.q, x); nodes += d; if (n.g < 0.0f) down += d; }
                        const double over = -(nodes + cuts) - most, can = pass == 0 ? cuts : down;
                        if (over > worst && can < -0.05) { worst = over; wx = x; give = can; }
                    }
                    if (wx == 0.0) break;
                    const double keep = std::clamp (1.0 + worst / give, 0.0, 1.0);    // (give is negative) how much of what may give way stays
                    if (pass == 0) { for (auto& h : f.helper) if (h.used && at (h.f, h.cut, h.q, wx) < -0.02) h.cut = (float) (h.cut * keep); }
                    else for (auto& n : f.node) if (n.used && n.g < 0.0f && at (n.f, n.g, n.q, wx) < -0.02) { n.g = (float) (n.g * keep); if (n.g > -1.0f) { n.g = 0.0f; n.used = false; --f.used; } }
                }
        }

        // MATCH (1.6.0): the nodes and the compressor that make THIS sound (averaged here) sound like the reference. The level difference is taken out first
        // (only the shape matters), the gain curve is the reference minus this sound, smoothed, and six bells are fitted to it.
        Fit fitMatch (const Learner& ref, float amount) const
        {
            Fit out; if (! ready() || ! ref.ready()) return out;
            std::array<double, N> w {};
            const auto lo = [] { for (int c = 0; c < N; ++c) if (sk::SpecAnalyser::colHz (c) >= 45.0) return c; return 0; }();
            const auto hi = [] { for (int c = N - 1; c >= 0; --c) if (sk::SpecAnalyser::colHz (c) <= 16000.0) return c; return N - 1; }();
            std::vector<double> inBand;
            for (int c = 0; c < N; ++c)
            {
                const double a = 10.0 * std::log10 (std::max (1.0e-12, pw[(size_t) c] / frames)), b = 10.0 * std::log10 (std::max (1.0e-12, ref.pw[(size_t) c] / ref.frames));
                w[(size_t) c] = b - a;
                if (c >= lo && c <= hi) inBand.push_back (w[(size_t) c]);
            }
            std::nth_element (inBand.begin(), inBand.begin() + (long) (inBand.size() / 2), inBand.end());
            const double mean = inBand.empty() ? 0.0 : inBand[inBand.size() / 2];       // the median: a few bumps do not drag the baseline
            for (int c = 0; c < N; ++c) w[(size_t) c] -= mean;                           // the same loudness: only the shape
            for (int pass = 0; pass < 3; ++pass) { std::array<double, N> t = w; for (int c = 1; c < N - 1; ++c) w[(size_t) c] = 0.25 * t[(size_t) c - 1] + 0.5 * t[(size_t) c] + 0.25 * t[(size_t) c + 1]; }
            NodeFit found[kNodes]; int n = 0;
            for (; n < kNodes; ++n)
            {
                int best = -1; double bv = 0.0;
                for (int c = lo; c <= hi; ++c) if (std::abs (w[(size_t) c]) > std::abs (bv)) { bv = w[(size_t) c]; best = c; }
                if (best < 0 || std::abs (bv) < 2.0) break;
                const double half = std::abs (bv) * 0.5; int l = best, r = best;
                while (l > lo && std::abs (w[(size_t) l - 1]) >= half && (w[(size_t) l - 1] > 0) == (bv > 0)) --l;
                while (r < hi && std::abs (w[(size_t) r + 1]) >= half && (w[(size_t) r + 1] > 0) == (bv > 0)) ++r;
                const double bwOct = std::max (0.3, (double) (r - l + 1) / 20.0);
                const double q = std::clamp (1.4427 / bwOct, 0.4, 4.0);
                const double f = sk::SpecAnalyser::colHz (best);
                found[n] = { (float) f, (float) std::clamp (bv * (double) amount * 0.01, -12.0, 12.0), (float) q, true };
                const Coef cf = peaking (48000.0, f, bv, q);
                for (int c = 0; c < N; ++c) w[(size_t) c] -= magDb (cf, sk::SpecAnalyser::colHz (c), 48000.0);
            }
            std::sort (found, found + n, [] (const NodeFit& a, const NodeFit& b) { return a.f < b.f; });
            static const float defF[kNodes] = { 90.0f, 250.0f, 1000.0f, 3500.0f, 7500.0f, 11000.0f };
            for (int k = 0; k < kNodes; ++k) out.node[k] = k < n ? found[k] : NodeFit { defF[k], 0.0f, 1.0f, false };
            out.used = n; out.hp = 20.0f;
            // the compressor: if this sound is peakier than the reference, squash it toward the reference's crest; if it is flatter, leave it alone
            const double d = (peakDb - rmsDb()) - (ref.peakDb - ref.rmsDb());
            out.threshold = (float) std::clamp (rmsDb() - 2.0, -40.0, -6.0);
            out.ratio = d > 9.0 ? 5.0f : d > 6.0 ? 3.5f : d > 3.0 ? 2.4f : d > 1.0 ? 1.6f : 1.2f;
            out.ok = true;
            return out;
        }

    private:
        // the smooth shape under a spectrum: at each column a straight line fitted over an octave either way (cut short at the ends, where a mean would bend),
        // fitted twice, the second time without the columns more than 3 dB off the first line (the peaks and holes we are looking for)
        static void baseline (const std::array<double, N>& a, std::array<double, N>& out)
        {
            const int span = 20;
            for (int c = 0; c < N; ++c)
            {
                double at = 0.0, slope = 0.0;
                for (int pass = 0; pass < 2; ++pass)
                {
                    double s0 = 0.0, s1 = 0.0, s2 = 0.0, sy = 0.0, sxy = 0.0;
                    for (int d = -span; d <= span; ++d)
                    {
                        const int k = c + d; if (k < 0 || k >= N) continue;
                        if (pass == 1 && std::abs (a[(size_t) k] - (at + slope * d)) > 3.0) continue;
                        s0 += 1.0; s1 += d; s2 += (double) d * d; sy += a[(size_t) k]; sxy += (double) d * a[(size_t) k];
                    }
                    if (s0 < 3.0) break;
                    const double den = s0 * s2 - s1 * s1;
                    slope = den > 1.0e-9 ? (s0 * sxy - s1 * sy) / den : 0.0; at = (sy - slope * s1) / s0;
                }
                out[(size_t) c] = at;
            }
        }
        std::array<double, N> pw {};
        std::vector<std::array<float, N>> hist;
        int frames = 0; double ms = 0.0, peakDb = -120.0, seconds = 0.0;
    };
}
