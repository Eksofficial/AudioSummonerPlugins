#pragma once

// Cabal, Codex: wavetables. A table is up to 128 frames (256 from a wavetable file), each kept as its 1023 partials (the full content of 2048 points).
//
// How it stays clean: a note does not read a stored wave. It works out its own cycle from the partials: frame and morph, then the warps, then tilt, odd / even
// and the cuts, with exactly as many partials as fit under the top of the band. All warps repeat once per cycle, so a warped cycle is again a plain set of
// partials and cannot alias. The cycle is read with a 4-point cubic B-spline (its loss is made up in the partials) and the next one is faded in over
// 128 samples (256 above 50 kHz), only when something has changed. A tie's FM moves the read point: from then on the note is read at 2x or more, and the
// number of partials follows the fastest movement.
//
// Options: 0 table (0..95 factory, kDrawn = the player's eight key frames, kFromSound = cut from the layer's sound), 1 morph (0 cross-fade, 1 spectral),
// 2 second warp (off, Bend, Sync, Fold, FM), 3 FM ratio 1..8 (0 = 1), 6 the second warp's amount in % (0 = 50),
// 4 random phase %, 5 edge (0 soft, 1 hard: how Sync, Bend and Fold turn their corners, and how steep the cuts are).
// Frame moves through the table; Morph pulls the present frame towards the table's last one.
//
// Tables are built off the audio thread: SpiritCodex::buildTable (i) before a sound is handed over, or buildWanted() on a timer. Until a table is there the
// note plays table 0 and asks for the one it wants. Tables stay for the life of the process, shared by all voices and instances.

#include "SpiritIdol.h"
#include <atomic>
#include <mutex>

namespace cnc
{
    struct CodexTable
    {
        static constexpr std::uint64_t kMagic = 0x436f64657854626cull;  // checked before Recording::codexTable is read
        static constexpr int kPartials = 1023, kRow = kPartials + 1;
        std::uint64_t magic = kMagic; int frames = 0; std::vector<std::int16_t> a, b; std::vector<float> gain;    // partial h of frame f: a, b [f * kRow + h] * gain[f]
        void setFrames (int n) { frames = n; a.assign ((size_t) (n * kRow), 0); b.assign ((size_t) (n * kRow), 0); gain.assign ((size_t) n, 0.0f); }
        size_t bytes() const { return sizeof (*this) + (a.size() + b.size()) * 2 + gain.size() * 4; }
        static constexpr float kRms = 0.15f, kPeak = 0.45f;
        void fillGaps (int first)                       // silent places repeat the frame before (or the first one heard)
        {
            for (int f = 0, l = first; f < frames; ++f) { if (gain[(size_t) f] > 0) { l = f; continue; } std::copy_n (a.begin() + l * kRow, (int) kRow, a.begin() + f * kRow); std::copy_n (b.begin() + l * kRow, (int) kRow, b.begin() + f * kRow); gain[(size_t) f] = gain[(size_t) l]; }
        }
        void put (int f, const float* A, const float* B)                // sets the level too: the same RMS for all frames, less for very peaky ones
        {
            float x[2048]; osc::toWave<1024> (A, B, kPartials, x, 2048); double e = 0; float top = 0, pk = 0;
            for (int h = 1; h <= kPartials; ++h) { e += 0.5 * ((double) A[h] * A[h] + (double) B[h] * B[h]); top = std::max (top, std::max (std::fabs (A[h]), std::fabs (B[h]))); }
            for (float v : x) pk = std::max (pk, std::fabs (v));
            if (! (e > 1.0e-14) || ! (top > 0)) return;
            const float g = std::min (kRms / (float) std::sqrt (e), kPeak / pk); gain[(size_t) f] = g * top / 32767.0f; const float q = 32767.0f / top;
            for (int h = 1; h <= kPartials; ++h) { a[(size_t) (f * kRow + h)] = (std::int16_t) std::lrint (A[h] * q); b[(size_t) (f * kRow + h)] = (std::int16_t) std::lrint (B[h] * q); }
        }
    };

    std::shared_ptr<const void> analyseCodex (const Recording&);        // for Recording::codexTable: a wavetable file frame for frame, else up to 128 single cycles cut along the sound

    namespace codex
    {
        constexpr int kTables = 96, kDrawn = 99, kFromSound = 100;
        inline const char* const kFamily[12] = { "Plain", "Torn", "Mouths", "Frequency", "Folded", "Pipes", "Metal", "Combs", "Machines", "Played", "Drifting", "Strange" };   // eight tables each
        inline const char* const kName[kTables] = {
            "Plain Shapes","Saw to Sine","Square to Saw","Narrow Pulse","Leaning Triangle","Harmonic Stair","Twin Saws","Stacked Squares",
            "Torn Saw","Torn Sine","Torn Pulse","Windowed Cry","Torn Triangle","Two Edges","Folded Tear","Rising Bell",
            "Ah to Ee","Oh to Ay","Oo to Ah","Five Vowels","Narrow Mouth","Two Mouths","Low Monk","Whispered",
            "FM One to One","FM One to Two","FM One to Three","FM One to Seven","FM Two to Three","FM Own Tail","FM Chain","FM Ratio Walk",
            "Sine Fold","Triangle Fold","Leaning Fold","Power Climb","Driven Sine","Rectified","Thin Peaks","Fold of Folds",
            "Drawbars","Stopped Pipe","Octaves Only","Fifths","Primes","Fibonacci","Every Third","Moving Band",
            "Struck Bar","Church Bell","Glass Rim","Gong Bloom","Tin Plate","Chime Ladder","Anvil Ring","Music Box",
            "Comb Sweep","Three Notches","Phaser Rows","Flanged Saw","Closing Door","Whistling Door","Lows Leave","Split Rows",
            "Few Bits","Held Steps","Bit Flip","Walsh Rows","Binary Words","Broken Ramp","Gate Train","Modulo Ladder",
            "Pluck Place","Bowed Box","Low Reed","Brass Swell","Double Reed","Hammered","Throat Horn","Glass Flute",
            "Fog","Ash","Embers","Static Choir","Cold Nave","Shifting Sand","Slow Tide","Murmuration",
            "Smeared Saw","Chirp","Tangled Ring","Logistic","Cantor Steps","Rough Coast","Moth Wing","Last Rite" };

        inline float hash (int a, int b, int c) { std::uint32_t x = (std::uint32_t) a * 73856093u ^ (std::uint32_t) b * 19349663u ^ (std::uint32_t) c * 83492791u; osc::Rng r; r.seed (x); return r.uni(); }
        inline float keyed (int id, int h, float t, int keys) { const float k = t * (float) keys; const int i = std::min (keys - 1, (int) k); const float a = hash (id, h, i), b = hash (id, h, i + 1); return a + (b - a) * osc::smooth01 (k - (float) i); }

        // One frame of factory table `id` at t = 0..1. Writes either one cycle x[n] (returns false) or partials A, B (returns true).
        inline bool frame (int id, float t, float* x, int n, float* A, float* B)
        {
            using std::fabs; using std::exp; using std::pow; using std::sqrt; using std::tanh; static constexpr int M = CodexTable::kPartials; static constexpr double TP = 2 * osc::kPi;      // static: the lambdas below use them, and the Windows compiler wants anything else captured
           
            auto fr = [] (double p) { return p - std::floor (p); }; auto si = [] (double p) { return std::sin (2 * osc::kPi * p); };
            auto saw = [&] (double p) { return 1 - 2 * fr (p); }; auto sq = [&] (double p) { return fr (p) < 0.5 ? 1.0 : -1.0; }; auto tri = [&] (double p) { p = fr (p); return p < 0.25 ? 4 * p : p < 0.75 ? 2 - 4 * p : 4 * p - 4; };
            auto wave = [&] (auto f) { for (int i = 0; i < n; ++i) x[i] = (float) f ((i + 0.5) / n); return false; };           // half a point in, so a jump falls between points
            auto part = [&] (auto f) { for (int h = 1; h <= M; ++h) { A[h] = 0; B[h] = (float) f (h); } return true; };
            auto turned = [&] (auto f, int seed) { for (int h = 1; h <= M; ++h) { const double m = f (h), q = TP * hash (seed, h, 77); A[h] = (float) (m * std::sin (q)); B[h] = (float) (m * std::cos (q)); } return true; };   // fixed random phases
            auto mix = [] (double a, double b, double f) { return a + (b - a) * f; };
            const double T = t; const int stage3 = std::min (2, (int) (T * 3)); const double f3 = T * 3 - stage3;
            static const double vow[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };   // A E I O U
            auto mouth = [&] (double hz, double f1, double f2, double f3_) { auto g = [hz] (double f, double w) { const double d = (hz - f) / w; return 1 / (1 + d * d); }; return g (f1, 70) + 0.6 * g (f2, 90) + 0.35 * g (f3_, 140) + 0.12 * g (3500, 300) + 0.004; };
            auto vowels = [&] (std::initializer_list<int> l, double f) { const int k = (int) l.size() - 1; const double q = f * k; const int i = std::min (k - 1, (int) q); const double u = q - i; const auto* a = vow[l.begin()[i]]; const auto* b = vow[l.begin()[i + 1]]; std::array<double, 3> r; for (int j = 0; j < 3; ++j) r[(size_t) j] = a[j] * pow (b[j] / a[j], u); return r; };
            auto sung = [&] (std::array<double, 3> v, double f0, double slope) { return part ([&] (int h) { return pow (h, -slope) * mouth (h * f0, v[0], v[1], v[2]); }); };
            auto listed = [&] (std::initializer_list<int> l, auto amp) { for (int h = 0; h <= M; ++h) A[h] = B[h] = 0; int k = 0; for (int h : l) if (h <= M) B[h] = (float) amp (k++, h); return true; };
            auto bump = [] (double x_, double c, double w) { const double d = (x_ - c) / w; return std::exp (-0.5 * d * d); };
            switch (id)
            {
                case 0:  return wave ([&] (double p) { const double w[4] = { saw (p), 0.75 * sq (p), 1.1 * tri (p), si (p) }; return mix (w[stage3], w[stage3 + 1], f3); });
                case 1:  return part ([&] (int h) { return pow (h, -(1 + 5 * T * T)); });
                case 2:  return part ([&] (int h) { return (h & 1 ? 1.0 : T) / h; });
                case 3:  { const double w = 0.5 - 0.47 * T; return wave ([&] (double p) { return p < w ? 1.0 : -1.0; }); }
                case 4:  { const double w = 0.5 - 0.485 * T; return wave ([&] (double p) { return p < w ? 2 * p / w - 1 : 1 - 2 * (p - w) / (1 - w); }); }
                case 5:  return part ([&] (int h) { return std::min (1.0, std::max (0.0, 2 + 38 * T - h)) / sqrt ((double) h); });
                case 6:  return wave ([&] (double p) { return saw (p) + saw (p + 0.5 * T); });
                case 7:  return wave ([&] (double p) { return sq (p) + T * 0.8 * sq (2 * p) + T * T * 0.7 * sq (4 * p) + T * T * T * 0.6 * sq (8 * p); });
                case 8:  return wave ([&] (double p) { return saw (p * (1 + 7 * T)); });
                case 9:  return wave ([&] (double p) { return si (p * (1 + 9 * T)); });
                case 10: return wave ([&] (double p) { return fr (p * (1 + 7 * T)) < 0.3 ? 1.0 : -1.0; });
                case 11: return wave ([&] (double p) { return si (p * (1 + 15 * T)) * (1 - p) * (1 - p); });
                case 12: return wave ([&] (double p) { return tri (p * (1 + 11 * T)); });
                case 13: return wave ([&] (double p) { return saw (p * (1 + 5 * T)) + saw (p * (1 + 8 * T) + 0.25 * T); });
                case 14: return wave ([&] (double p) { return std::sin (3.2 * si (p * (1 + 4 * T))); });
                case 15: return wave ([&] (double p) { return (0.5 - 0.5 * std::cos (TP * p)) * std::cos (TP * (p - 0.5) * (1 + 23 * T)); });
                case 16: return sung (vowels ({ 0, 1, 2 }, T), 110, 0.8);
                case 17: return sung (vowels ({ 3, 0, 1 }, T), 130, 0.7);
                case 18: return sung (vowels ({ 4, 3, 0 }, T), 98, 0.9);
                case 19: return sung (vowels ({ 0, 1, 2, 3, 4 }, T), 110, 0.6);
                case 20: { const double c = 2 * pow (30, T); return part ([&] (int h) { return bump (h, c, 0.6 + 0.09 * c) + 0.12 / h; }); }
                case 21: { const double c = 2 * pow (24, T), d = 48 / c * 2; return part ([&] (int h) { return bump (h, c, 0.8 + 0.1 * c) + 0.7 * bump (h, d, 0.8 + 0.1 * d) + 0.15 / h; }); }
                case 22: { const auto v = vowels ({ 4, 3, 4, 0 }, T); return part ([&] (int h) { return pow (h, -0.5) * mouth (h * 55.0, v[0] * 0.85, v[1] * 0.85, v[2] * 0.85); }); }
                case 23: { const auto v = vowels ({ 2, 0, 4 }, T); return turned ([&] (int h) { return pow (h, -0.35) * mouth (h * 90.0, v[0], v[1], v[2]) * (0.4 + 1.2 * hash (id, h, 3)); }, id); }
                case 24: return wave ([&] (double p) { return si (p + 1.3 * T * si (p)); });
                case 25: return wave ([&] (double p) { return si (p + 1.1 * T * si (2 * p)); });
                case 26: return wave ([&] (double p) { return si (p + 1.0 * T * si (3 * p)); });
                case 27: return wave ([&] (double p) { return si (p + 0.8 * T * si (7 * p)); });
                case 28: return wave ([&] (double p) { return 0.6 * si (p) + si (2 * p + 0.9 * T * si (3 * p)); });
                case 29: { double y = 0; for (int k = 0; k < 4; ++k) for (int i = 0; i < n; ++i) { const double w = std::sin (TP * (i + 0.5) / n + 1.25 * T * y); y += 0.5 * (w - y); x[i] = (float) y; } return false; }
                case 30: return wave ([&] (double p) { return si (p + 0.6 * T * si (2 * p + 0.6 * T * si (5 * p))); });
                case 31: { const double q = 1 + 11 * T; const int r = (int) q; const double f = q - r; return wave ([&] (double p) { return mix (si (p + 0.4 * si (r * p)), si (p + 0.4 * si ((r + 1) * p)), f); }); }
                case 32: return wave ([&] (double p) { return std::sin ((0.4 + 9.5 * T) * si (p)); });
                case 33: return wave ([&] (double p) { return tri (0.25 * (0.98 + 7 * T) * si (p)); });
                case 34: return wave ([&] (double p) { return std::sin ((0.5 + 7 * T) * (si (p) + 0.6)); });
                case 35: { const double e = pow (2, 3.6 - 6.5 * T); return wave ([&] (double p) { const double s = si (p); return (s < 0 ? -1 : 1) * pow (fabs (s), e); }); }
                case 36: return wave ([&] (double p) { return tanh ((0.6 + 14 * T * T) * (si (p) + 0.35 * T)); });
                case 37: return wave ([&] (double p) { const double s = si (p); return mix (s, 2.2 * fabs (std::sin (osc::kPi * p)) + 0.4 * fabs (s), T); });
                case 38: { const double k = 1 + 60 * T * T; return wave ([&] (double p) { return pow (0.5 + 0.5 * si (p), k) - 0.7 * T * pow (0.5 - 0.5 * si (p + 0.13), k); }); }
                case 39: return wave ([&] (double p) { return std::sin (3 * std::sin ((0.4 + 4 * T) * si (p))); });
                case 40: { const double k = T * 8; return listed ({ 1, 2, 3, 4, 6, 8, 10, 12, 16 }, [&] (int j, int) { return std::min (1.0, std::max (0.0, k - j + 1)) * 0.85; }); }
                case 41: return part ([&] (int h) { return h & 1 ? pow (h, -(2.6 - 1.9 * T)) : 0.03 / h; });
                case 42: return listed ({ 1, 2, 4, 8, 16, 32, 64, 128, 256 }, [&] (int j, int) { return pow (0.25 + 0.72 * T, j); });
                case 43: return listed ({ 1, 3, 9, 27, 81, 243, 2, 6, 18, 54, 162 }, [&] (int j, int) { return j < 6 ? pow (0.3 + 0.6 * T, j) : T * 0.7 * pow (0.6, j - 6); });
                case 44: return part ([&] (int h) { bool pr = h > 1; for (int d = 2; d * d <= h; ++d) if (h % d == 0) { pr = false; break; } return h == 1 ? 1.0 : pr ? pow (h, -(2 - 1.6 * T)) : 0.0; });
                case 45: return listed ({ 1, 2, 3, 5, 8, 13, 21, 34, 55, 89, 144, 233 }, [&] (int j, int) { return pow (0.35 + 0.57 * T, j); });
                case 46: { const double k = T * 2; return part ([&] (int h) { const double a = h % 3 == 1 ? 1 : 0, b = h % 4 == 1 ? 1 : 0, c = h % 5 == 1 || h % 5 == 2 ? 1 : 0; return (k < 1 ? mix (a, b, k) : mix (b, c, k - 1)) / pow (h, 0.8); }); }
                case 47: { const double c = 1 + 47 * T * T; return part ([&] (int h) { return bump (h, c, 0.9 + 0.03 * c) + (h == 1 ? 0.25 : 0); }); }
                case 48: return listed ({ 1, 3, 5, 9, 13, 18, 25, 33, 41, 52 }, [&] (int j, int h) { return pow (0.93, j) * exp (-T * 0.35 * h) + (j == 0 ? 0.3 : 0); });
                case 49: return listed ({ 1, 2, 4, 5, 6, 8, 11, 12, 16, 21, 24, 31, 40 }, [&] (int j, int h) { const double l[13] = { 0.5, 0.8, 1, 0.75, 0.5, 0.7, 0.4, 0.4, 0.35, 0.3, 0.25, 0.2, 0.16 }; return l[j] * exp (-T * 0.18 * h); });
                case 50: return listed ({ 1, 2, 5, 9, 14, 20, 27, 35, 44, 54 }, [&] (int j, int) { return exp (-0.5 * (j - 9 * T) * (j - 9 * T) / 2.2) + (j == 0 ? 0.35 : 0); });
                case 51: return turned ([&] (int h) { return (h == 1 ? 1 : 0.7 * T * hash (id, h, 1) * hash (id, h, 2)) * exp (-h / (2 + 70 * T)); }, id);
                case 52: return turned ([&] (int h) { return h == 1 ? 0.6 : hash (id, h, 1) > 0.78 ? pow (h, -0.4) * keyed (id, h + 500, t, 4) * exp (-h / 160.0) : 0.0; }, id);
                case 53: return listed ({ 1, 4, 7, 11, 16, 22, 29, 37, 46, 56, 67, 79 }, [&] (int j, int) { return pow (0.4 + 0.55 * T, j) * (0.75 + 0.25 * std::cos (j * 2.1 + 6 * T)); });
                case 54: { const double c = 10 + 34 * T; return part ([&] (int h) { return 0.5 / (h * h) + bump (h, c, 5) * hash (id, h, 1) * 0.5 + 0.35 * bump (h, 2.3 * c, 7) * hash (id, h, 2); }); }
                case 55: return listed ({ 1, 4, 10, 18, 28, 41 }, [&] (int j, int) { return j == 0 ? 1.0 : (0.05 + T) * pow (0.72, j); });
                case 56: return part ([&] (int h) { return fabs (std::cos (osc::kPi * h * 0.5 * (0.02 + 0.98 * T))) / h; });
                case 57: { const double c = 2 * pow (20, T); return part ([&] (int h) { return (1 - 0.98 * bump (h, c, 0.25 * c)) * (1 - 0.98 * bump (h, 2.4 * c, 0.5 * c)) * (1 - 0.98 * bump (h, 5 * c, c)) / pow (h, 0.7); }); }
                case 58: return part ([&] (int h) { return (0.5 + 0.5 * std::cos (4 * std::atan (h / (1 + 30 * T * T)) * 2)) / pow (h, 0.75); });
                case 59: return wave ([&] (double p) { return saw (p) - 0.95 * saw (p + 0.002 + 0.23 * T); });
                case 60: { const double c = 200 * pow (0.004, T); return part ([&] (int h) { const double r = h / c; return 1 / (h * sqrt (1 + r * r * r * r * r * r)); }); }
                case 61: { const double c = 1.5 * pow (50, T); return part ([&] (int h) { const double r = h / c, d = 1 - r * r; return 1 / (h * sqrt (d * d + 0.02 * r * r)); }); }
                case 62: { const double c = 60 * T; return part ([&] (int h) { return pow (h, -0.8) * (c < 0.01 ? 1 : 1 / sqrt (1 + pow (c / h, 4))); }); }
                case 63: { const double c = 1 + 40 * T; return part ([&] (int h) { const bool odd = h & 1; return ((h < c) == odd ? 1.0 : 0.04) / h; }); }
                case 64: { const double q = pow (2, 0.02 + 4 * (1 - T)); return wave ([&] (double p) { return (std::floor (si (p) * q) + 0.5) / q; }); }
                case 65: { const double q = 64 * pow (0.047, T); return wave ([&] (double p) { return si ((std::floor (p * q) + 0.5) / q); }); }
                case 66: { const int k = (int) (T * 48 + 0.5); return wave ([&] (double p) { const int i = (int) (p * 128); return (((i ^ ((i * k) >> 6)) & 127) - 63.5) / 63.5; }); }
                case 67: { const double q = 1 + 14 * T; const int r = (int) q; auto wal = [&] (int m, double p) { int v = ((int) (p * 16)) & m, c = 0; while (v) { c ^= v & 1; v >>= 1; } return c ? -1.0 : 1.0; }; return wave ([&] (double p) { return mix (wal (r, p), wal (std::min (15, r + 1), p), q - r); }); }
                case 68: return wave ([&] (double p) { const int k = (int) (p * 24); return osc::clampf ((keyed (id, k, t, 7) - 0.5f) * 14, -1, 1); });
                case 69: return wave ([&] (double p) { const int k = (int) (p * 9); return mix (saw (p), saw (p * (1 + std::floor (hash (id, k, 1) * 5))) * (hash (id, k, 2) > 0.4 ? 1 : -1), T); });
                case 70: { const double k = 1 + 15 * T; return wave ([&] (double p) { return saw (p) * (T < 0.004 ? 1 : 0.5 + 0.5 * tanh (6 * si (p * std::floor (k + 0.999)) + 6 * (1 - T))); }); }
                case 71: return wave ([&] (double p) { return saw (p) + T * saw (3 * p) * 0.8 + T * T * saw (7 * p) * 0.7 + T * T * T * saw (13 * p) * 0.6; });
                case 72: { const double d = 0.5 - 0.48 * T; return part ([&] (int h) { return std::sin (osc::kPi * h * d) / (h * pow (h, 1 - 0.5 * T)); }); }
                case 73: return part ([&] (int h) { const double f = h * 196.0; return exp (-h * 0.09 * (1 - T)) / h * (0.35 + bump (f, 280, 60) + 0.9 * bump (f, 480, 90) + 0.7 * bump (f, 1100, 250) + 1.6 * bump (f, 2900, 700)); });
                case 74: return part ([&] (int h) { return (h & 1 ? 1.0 : 0.05 + 0.75 * T) / pow (h, 0.9) / sqrt (1 + pow (h / (5 + 16 * T), 4)); });
                case 75: return part ([&] (int h) { return exp (-h / (0.7 + 22 * T * T)) * (0.6 + bump (h, 4, 2.5)); });
                case 76: return part ([&] (int h) { const double f = h * 220.0; return pow (h, -0.5) * (0.1 + bump (f, 1100 + 400 * T, 300) + 0.6 * bump (f, 3000 + 600 * T, 500)) * exp (-h / 60.0); });
                case 77: return part ([&] (int h) { return fabs (std::sin (osc::kPi * h / 8.0)) * exp (-h * (0.02 + 0.5 * T * T)) / pow (h, 0.7) + (h == 1 ? 0.2 : 0); });
                case 78: { const double c = 300 * pow (6, T); return part ([&] (int h) { const double f = h * 82.0; return pow (h, -0.3) * (bump (f, c, 120) + 0.5 * bump (f, 2.1 * c, 160) + 0.06) * exp (-f / 5000); }); }
                case 79: return turned ([&] (int h) { return h == 1 ? 1 : h == 2 ? 0.35 * T + 0.05 : h == 3 ? 0.3 * T : 0.05 * T * hash (id, h, 1) * exp (-h / 50.0); }, id);
                case 80: return turned ([&] (int h) { return pow (keyed (id, h, t, 5), 2.0) / h + (h == 1 ? 0.25 : 0); }, id);
                case 81: return turned ([&] (int h) { return keyed (id, h, t, 7) * pow (h, -0.55) * exp (-h / 200.0); }, id);
                case 82: return turned ([&] (int h) { return pow (keyed (id, h, t, 6), 9.0) * pow (h, -0.4) * exp (-h / 90.0) + (h == 1 ? 0.12 : 0); }, id);
                case 83: { const double a = 400 + 500 * keyed (id, 1, t, 5), b = 900 + 1400 * keyed (id, 2, t, 5); return turned ([&] (int h) { return pow (h, -0.6) * mouth (h * 100.0, a, b, 2700); }, id); }
                case 84: return listed ({ 1, 2, 3, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 64 }, [&] (int j, int) { return pow (0.87, j) * (0.1 + pow (keyed (id, j, t, 5), 2.0)); });
                case 85: return wave ([&] (double p) { const double q = p * 48; const int k = (int) q; const float a = keyed (id, k, t, 6), b = keyed (id, (k + 1) % 48, t, 6); return a + (b - a) * osc::smooth01 ((float) (q - k)) - 0.5; });
                case 86: return part ([&] (int h) { return (0.55 + 0.45 * std::cos (h * 0.9 + TP * T * (1 + (h % 4)))) / pow (h, 0.85); });
                case 87: return part ([&] (int h) { double s = 0.15 / h; for (int k = 0; k < 5; ++k) { const double c = 1 + 40 * pow (keyed (id, k, t, 5), 2.0f); s += bump (h, c, 0.7 + 0.05 * c) * 0.6; } return s; });
                case 88: for (int h = 1; h <= M; ++h) { const double q = 0.35 * T * T * h * h; A[h] = (float) (std::sin (q) / h); B[h] = (float) ((1 + std::cos (q)) / h); } return true;      // a saw and its smeared twin
                case 89: return wave ([&] (double p) { return si (p + 12 * T * p * p * (1 - p)); });
                case 90: return wave ([&] (double p) { return si (p + 0.5 * T * si (2 * p + 0.2) + 0.35 * T * si (5 * p) + 0.2 * T * T * si (11 * p)); });
                case 91: { double y = 0.31, v[33]; const double r = 3.0 + 0.99 * T; for (double& q : v) { y = r * y * (1 - y); q = y; } v[32] = v[0]; return wave ([&] (double p) { const double q = p * 32; const int k = (int) q; return mix (v[k], v[k + 1], osc::smooth01 ((float) (q - k))) - 0.6 + 0.3 * si (p); }); }
                case 92: return wave ([&] (double p) { double y = 0, s = 0.5, q = p; for (int k = 0; k < 9; ++k) { q *= 3; const int d = std::min (2, (int) q); q -= d; if (d == 1) { y += s; break; } y += s * (d / 2); s *= 0.5; } return mix (saw (p), 1 - 2 * y, T); });
                case 93: { const double a = 0.15 + 0.7 * T; for (int h = 0; h <= M; ++h) A[h] = B[h] = 0; double g = 1; for (int h = 1; h <= M; h *= 3, g *= a) B[h] = (float) g; g = 0.6 * a; for (int h = 2; h <= M; h = h * 5 / 2, g *= a) A[h] = (float) g; return true; }
                case 94: { const double k = 5 * T; return wave ([&] (double p) { return exp (k * (std::cos (TP * p) - 1)) * si (p * (1 + std::floor (2 + 6 * T)) + 0.3 * T * si (p)) + 0.2 * si (p); }); }
                default: return wave ([&] (double p) { const double w[4] = { si (p), std::sin (5 * si (p)), saw (p * 3.4) * (1 - p), osc::clampf ((float) (4 * si (p + 0.6 * si (5 * p))), -1, 1) }; return mix (w[stage3], w[stage3 + 1], f3); });
            }
        }

        struct Bank
        {
            std::array<std::atomic<const CodexTable*>, kTables> slot; std::array<std::atomic<bool>, kTables> wanted; std::array<std::unique_ptr<const CodexTable>, kTables> own; std::mutex lock;
            Bank() { for (auto& s : slot) s.store (nullptr); for (auto& w : wanted) w.store (false); }
        };
        inline Bank& bank() { static Bank b; return b; }
    }

    // Every plain value that belongs to one note. start() replaces it whole, so a used object cannot differ from a fresh one.
    struct CodexNote
    {
        int cur = 0, fade = 0, fadeOver = 0, since = 1 << 20, stagger = 0, strikeFade = 0, srcTable = -1; bool first = true, running = false, wasRunning = false, drawnOk = false;
        double ph = 0, phG = 0, startAt = 0; float rndPhase = 0, offNow = 0, pendVel = -1, topOld = -1;
    };

    class SpiritCodex : public Spirit, private CodexNote
    {
    public:
        static constexpr int kTables = codex::kTables, kDrawn = codex::kDrawn, kFromSound = codex::kFromSound;
        static const char* tableName (int i) { return i >= 0 && i < kTables ? codex::kName[i] : i == kDrawn ? "Drawn by hand" : i == kFromSound ? "From the sound" : ""; }
        static const char* familyName (int i) { return i >= 0 && i < kTables ? codex::kFamily[i / 8] : ""; }

        // ---- not for the audio thread
        static const CodexTable& buildTable (int i)                     // about 40 ms the first time, then nothing
        {
            auto& b = codex::bank(); i = std::max (0, std::min (kTables - 1, i)); const std::lock_guard<std::mutex> g (b.lock);
            if (auto* t = b.slot[(size_t) i].load (std::memory_order_acquire)) return *t;
            auto t = std::make_unique<CodexTable>(); constexpr int F = 128, N = 4096; t->setFrames (F); std::vector<float> x ((size_t) N), A ((size_t) CodexTable::kRow), B ((size_t) CodexTable::kRow);
            for (int f = 0; f < F; ++f) { if (! codex::frame (i, (float) f / (F - 1), x.data(), N, A.data(), B.data())) osc::toPartials<N / 2> (x.data(), N, A.data(), B.data(), CodexTable::kPartials); t->put (f, A.data(), B.data()); }
            const auto* p = t.get(); b.own[(size_t) i] = std::move (t); b.slot[(size_t) i].store (p, std::memory_order_release); b.wanted[(size_t) i].store (false); return *p;
        }
        static int buildWanted() { int n = 0; for (int i = 0; i < kTables; ++i) if (codex::bank().wanted[(size_t) i].load()) { buildTable (i); ++n; } return n; }
        // One plain cycle for the window's pictures: any table, any frame 0..127. Safe on any thread; false when the table is not there yet.
        static bool picture (const LayerData* ld, int table, float frame, float* out, int n)
        {
            Source s; s.pick (ld, table); if (! s.table && ! s.drawn) return false; float A[kRow], B[kRow]; const int h = std::min (n / 2 - 1, (int) CodexTable::kPartials);
            s.mix (osc::clampf (frame, 0, 127) / 127.0f, 0, false, h, A, B); osc::toWave<2048> (A, B, h, out, n); return true;       // n a power of two, 8..4096
        }

        // ---- Spirit
        void prepare (double sampleRate, int oversample) override
        {
            sr = sampleRate > 1000 ? sampleRate : 48000; os = oversample >= 8 ? 8 : oversample >= 4 ? 4 : 2; hop = sr > 50000 ? 256 : 128; buildTable (0); help(); osc::tapsLast(); osc::tapsFirst(); osc::twiddle();
            life.prepare (sr); tap.sr = sr; fadeLen = std::max (8, (int) (0.0025 * sr)); start ({}, nullptr, 1);
        }
        void start (const NoteInfo& ni, const LayerData* layer, std::uint32_t seed) override
        {
            static_cast<CodexNote&> (*this) = CodexNote(); info = ni; ld = layer; rng.seed (seed); wander.start (rng); stagger = (int) (rng.next() % (std::uint32_t) (hop / kBlock)); rndPhase = rng.uni(); life.start(); tap.reset(); down.reset(); up.reset();
            guard.reset(); src = Source(); made = Want(); for (auto& c : cyc) { c.n = 4; c.inside = false; for (int i = 0; i < 8; ++i) c.w[(size_t) i] = 0; }
            // the drawn frames become partials here, once per note: no memory is asked for
            if (ld) for (auto& f : ld->drawn) for (float v : f) if (v > 1.0e-4f || v < -1.0e-4f) drawnOk = true;
        }
        void release() override { life.released = true; }
        void choke() override { life.choke (false); }
        bool silent() const override { return life.released && life.still(); }
        unsigned accepts() const override { return acStrike | acFM; }
        void bands (float out[kBands]) const override { tap.bands (out); }

        void render (SpiritBlock& b) override
        {
            using namespace osc;
            const float hz = clampf (b.pitchHz[kBlock - 1], 1.0f, (float) (0.45 * sr)); pickSource ((int) (clampf (b.opt[0], 0, 100) + 0.5f));
            if (b.fm && ! running) running = true;
            if (running) guard.read (b.fm, kBlock);

            Want w = want (b, hz); since += kBlock;
            const bool now = running && w.partials < made.partials; const int len = now ? kBlock : w.warps() && w.partials > 180 ? 2 * hop : hop;       // sidebands on their way: at once. Warps on low notes cost most, and are worked out half as often.
            if (first)
            {
                first = false; const float rp = clampf (b.opt[4], 0, 100) * 0.01f; float r = rp * rndPhase; if (info.unisonCount > 1 && info.unison > 0) r = rndPhase; ph = startAt = r; offNow = w.phase;
                make (cyc[0], w); made = w; since = -stagger * kBlock; fadeOver = 0;
            }
            else if (fadeOver == 0 && (since >= len || now) && differs (w, made)) { make (cyc[1 - cur], w); made = w; fade = 0; fadeOver = len; since = 0; }

            float x[kBlock]; const int at = b.strikeAt >= 0 && b.strikeAt < kBlock ? b.strikeAt : -1; if (at >= 0) pendVel = b.strikeVel; int hitAt = -1; float hitVel = 0;
            float offTo = w.phase; offTo -= std::floor (offTo - offNow + 0.5f); const float offStep = (offTo - offNow) / kBlock; const double k = 1.0 / sr;
            float fmOs[kBlock * kMaxOs], y[kBlock * kMaxOs]; if (running) { static const float zero[kBlock] {}; up.run (b.fm ? b.fm : zero, fmOs, kBlock, os); guard.hold (fmOs, kBlock * os, os, (float) (2 * hz / sr)); }
            if (running && ! wasRunning)            // the higher rate starts here: fill its filter with what has already been played, so nothing jumps
            {
                const double inc = clampf (b.pitchHz[0], 1.0f, (float) (0.45 * sr)) * k, d = Down::delay (os); const float off0 = cyc[cur].inside ? 0.0f : offNow; float pre[kBlock];
                for (int i = 0; i < kBlock * os; ++i) y[i] = cyc[cur].read (ph + off0 + inc * ((double) i / os - kBlock + d));
                down.reset(); down.run (y, pre, kBlock, os); wasRunning = true;
            }
            if (! running) wasRunning = false;
            for (int i = 0; i < kBlock; ++i)
            {
                if (pendVel >= 0 && (at < 0 || i >= at) && strikeFade == 0) { phG = ph; ph = startAt; strikeFade = fadeLen; hitAt = i; hitVel = pendVel; pendVel = -1; }
                const double inc = clampf (b.pitchHz[i], 1.0f, (float) (0.45 * sr)) * k; const float off = offNow + offStep * (float) (i + 1);
                const float sf = strikeFade > 0 ? smooth01 ((float) strikeFade / (float) fadeLen) : 0.0f; const float xf = fadeOver > 0 ? (float) fade / (float) fadeOver : 0.0f;
                auto at1 = [&] (double p) { const Cycle& c = cyc[cur]; float v = c.read (p + (c.inside ? 0.0f : off)); if (fadeOver > 0) { const Cycle& d = cyc[1 - cur]; v += (d.read (p + (d.inside ? 0.0f : off)) - v) * xf; } return v; };
                if (! running) { x[i] = at1 (ph); if (sf > 0) x[i] += (at1 (phG) - x[i]) * sf; }
                else
                {
                    const double ahead = inc * Down::delay (os), step = inc / os;
                    for (int o = 0; o < os; ++o) { const double m = ahead + step * o + fmOs[i * os + o] * kFmCycles; float v = at1 (ph + m); if (sf > 0) v += (at1 (phG + m) - v) * sf; y[i * os + o] = v; }
                }
                ph += inc; if (ph >= 1) ph -= 1;
                if (strikeFade > 0) { phG += inc; if (phG >= 1) phG -= 1; --strikeFade; }
                if (fadeOver > 0 && ++fade >= fadeOver) { cur = 1 - cur; fadeOver = 0; }
            }
            offNow = offTo - std::floor (offTo); if (running) down.run (y, x, kBlock, os);
            // offNow was wrapped by whole cycles only, so the read point has not moved
            const float top = fadeHigh (hz, sr); if (topOld < 0) topOld = top; if (top < 1 || topOld < 1) for (int i = 0; i < kBlock; ++i) x[i] *= topOld + (top - topOld) * (float) (i + 1) / kBlock; topOld = top;
            life.run (x, kBlock, hitAt, hitVel); tap.write (x, kBlock); for (int i = 0; i < kBlock; ++i) b.outL[i] = b.outR[i] = x[i];
        }

        void view (SpiritView& v) const override
        {
            v = SpiritView(); v.na = v.nb = 256; v.level = life.peak; v.pos = made.frame * 127.0f; const Cycle& c = cyc[cur];
            for (int i = 0; i < 256; ++i) v.a[(size_t) i] = c.read (i / 256.0 + (c.inside ? 0.0f : offNow));
            if (src.table || src.drawn) { float A[kRow], B[kRow]; src.mix (made.frame, made.morph, made.spectral, 127, A, B); osc::toWave<2048> (A, B, 127, v.b.data(), 256); }
        }

    private:
        static constexpr int kRow = CodexTable::kRow, kMaxN = 4096;
        struct Help                                 // log2 of the partial's number; what makes up for the B-spline's loss
        {
            std::array<float, kRow> lg {}; std::array<float, 2049> up {};
            Help() { for (int h = 1; h < kRow; ++h) lg[(size_t) h] = (float) std::log2 ((double) h); up[0] = 1; for (int i = 1; i <= 2048; ++i) { const double x = osc::kPi * i / 4096.0, s = std::sin (x) / x; up[(size_t) i] = (float) (1 / (s * s * s * s)); } }
        };
        static const Help& help() { static const Help h; return h; }

        struct Cycle
        {
            int n = 256; bool inside = false; std::array<float, kMaxN + 4> w {};          // w[i + 1] = point i; `inside`: the Phase dial is already in the wave
            float read (double p) const
            {
                p -= (double) (std::int64_t) p; if (p < 0) p += 1; const double q = p * n; int i = (int) q; if (i >= n) i = n - 1; const float f = (float) (q - i), g = 1 - f, f2 = f * f, g2 = g * g; const float* s = w.data() + i;
                return (g2 * g * s[0] + (4 - 6 * f2 + 3 * f2 * f) * s[1] + (4 - 6 * g2 + 3 * g2 * g) * s[2] + f2 * f * s[3]) * (1.0f / 6.0f);
            }
            float quick (float p) const                 // the same for 0 <= p < 64, in single precision: only for working out the next cycle
            {
                const float q = p * (float) n; const int k = (int) q; const float f = q - (float) k, g = 1 - f, f2 = f * f, g2 = g * g; const float* s = w.data() + (k & (n - 1));
                return (g2 * g * s[0] + (4 - 6 * f2 + 3 * f2 * f) * s[1] + (4 - 6 * g2 + 3 * g2 * g) * s[2] + f2 * f * s[3]) * (1.0f / 6.0f);
            }
            void close() { w[0] = w[(size_t) n]; w[(size_t) n + 1] = w[1]; w[(size_t) n + 2] = w[2]; w[(size_t) n + 3] = w[3]; }
        };

        struct Source                               // where the frames come from
        {
            const CodexTable* table = nullptr; const LayerData* drawn = nullptr;
            void pick (const LayerData* ld, int i)
            {
                table = nullptr; drawn = nullptr;
                if (i == kFromSound && ld && ld->sound && ld->sound->codexTable) { const auto* t = static_cast<const CodexTable*> (ld->sound->codexTable.get()); if (t->magic == CodexTable::kMagic && t->frames > 0) { table = t; return; } }
                if (i == kDrawn && ld) { drawn = ld; return; }
                table = codex::bank().slot[(size_t) (i >= 0 && i < kTables ? i : 0)].load (std::memory_order_acquire);
            }
            int frames() const { return drawn ? 8 : table ? table->frames : 0; }
            void one (int f, int H, float* A, float* B) const
            {
                if (table) { const float g = table->gain[(size_t) f]; const auto* a = table->a.data() + f * kRow; const auto* b = table->b.data() + f * kRow; for (int h = 1; h <= H; ++h) { A[h] = g * (float) a[h]; B[h] = g * (float) b[h]; } return; }
                // 64 points joined by straight lines: the points' own partials, repeated upwards and falling with sinc squared
                const auto& d = drawn->drawn[(size_t) f]; float a[33], b[33], x[64]; for (int i = 0; i < 64; ++i) x[i] = osc::clampf (d[(size_t) i], -1, 1);
                osc::toPartials<32> (x, 64, a, b, 31); a[32] = b[32] = 0; for (int i = 0; i < 64; ++i) a[32] += (i & 1 ? -x[i] : x[i]) / 32.0f;
                double e = 0; for (int h = 1; h <= 32; ++h) e += 0.5 * (a[h] * a[h] + b[h] * b[h]); const float g = e > 1.0e-7 ? std::min (6.0f, CodexTable::kRms / (float) std::sqrt (e)) : 0.0f;
                for (int h = 1; h <= H; ++h)
                {
                    const int m = h & 63; const float s = m == 0 ? 0.0f : osc::sin1 ((float) m / 128.0f) / ((float) osc::kPi * (float) h / 64.0f), k = g * s * s;       // sin (pi h / 64) squared repeats every 64
                    A[h] = k * a[m <= 32 ? m : 64 - m]; B[h] = m <= 32 ? k * b[m] : -k * b[64 - m];
                }
            }
            static void blend (float* A, float* B, const float* C, const float* D, int H, float t, bool spectral)
            {
                if (! spectral) { for (int h = 1; h <= H; ++h) { A[h] += (C[h] - A[h]) * t; B[h] += (D[h] - B[h]) * t; } return; }
                const float u = 1 - t;              // levels glide, phases turn the short way
                for (int h = 1; h <= H; ++h)
                {
                    const float p = std::sqrt (A[h] * A[h] + B[h] * B[h]), q = std::sqrt (C[h] * C[h] + D[h] * D[h]), ip = p > 1.0e-9f ? u / p : 0.0f, iq = q > 1.0e-9f ? t / q : 0.0f;
                    float x = A[h] * ip + C[h] * iq, y = B[h] * ip + D[h] * iq; const float r = std::sqrt (x * x + y * y);
                    if (r < 1.0e-4f) { x = B[h] * ip; y = -A[h] * ip; }
                    const float m = (u * p + t * q) / std::max (1.0e-9f, std::sqrt (x * x + y * y)); A[h] = x * m; B[h] = y * m;
                }
            }
            void mix (float pos, float morph, bool spectral, int H, float* A, float* B) const         // pos 0..1 through the table
            {
                const int n = frames(); const float q = pos * (float) (n - 1); const int i = std::max (0, std::min (n - 1, (int) q)); const float f = q - (float) i; float C[kRow], D[kRow];
                one (i, H, A, B); if (f > 1.0e-4f && i + 1 < n) { one (i + 1, H, C, D); blend (A, B, C, D, H, f, spectral); }
                if (morph > 0 && i + 1 < n) { one (n - 1, H, C, D); blend (A, B, C, D, H, morph, spectral); }
            }
        };

        struct Want
        {
            const void* source = nullptr; float frame = 0, morph = 0, low = 0, high = 1.0e9f, bend = 0, sync = 1, fold = 0, phase = 0, tilt = 0, odd = 0, amount = 0.5f; int second = 0, ratio = 1, partials = 1; bool spectral = false, hard = false;
            bool warps() const { return std::fabs (bend) > 0.002f || sync > 1.001f || fold > 0.002f || second > 0; }
        };

        Want want (const SpiritBlock& b, float hz)
        {
            using osc::clampf; Want w; const float jit = clampf (b.dial[3], 0, 100) * 0.01f, move = wander.step (rng, (float) (14.0 * kBlock / sr));
            const float across = info.unisonCount > 1 ? (float) info.unison / (float) (info.unisonCount - 1) - 0.5f : 0.0f;
            w.source = src.table ? (const void*) src.table : (const void*) src.drawn; w.frame = clampf (b.dial[0] + clampf (b.dial[2], 0, 32) * across + jit * 28.0f * move, 0, 127) / 127.0f; w.morph = clampf (b.dial[1], 0, 100) * 0.01f; w.spectral = b.opt[1] >= 0.5f;
            // Partials up to the top of the band; those that fold back do so above 20 kHz. While FM runs: only those whose sidebands stay clear of the band.
            const float f = (float) (hz / sr); int H = std::max (1, std::min ((int) CodexTable::kPartials, (int) (0.49f / f)));
            if (running && guard.amp > 0)
            {
                const float beta = guard.index(), fm = guard.speed(), lim = (float) os - 0.46f; auto fits = [&] (int h) { return beta * (float) h <= osc::indexRoom ((lim - f * (float) h) / fm); };
                if (! fits (H)) { int lo = 1; while (H - lo > 1) { const int m = (lo + H) / 2; if (fits (m)) lo = m; else H = m; } H = lo; } if (0.49f / f >= 2) H = std::max (H, 2);
            }
            w.partials = H; if (made.source) { const float now = (float) made.partials * hz; if (! running && now < (float) sr - 20500.0f && now > std::min (20000.0f, 0.44f * (float) sr) && made.partials <= CodexTable::kPartials) w.partials = made.partials; else if (made.partials == CodexTable::kPartials && H == made.partials) w.partials = H; else if (running && H >= made.partials && H < made.partials + 1 + made.partials / 7) w.partials = made.partials; }
            w.low = std::min (clampf (b.dial[4], 0, 128), 0.6f * (float) w.partials); const float hc = clampf (b.dial[5], 200, 20000); w.high = hc >= 19950.0f ? 1.0e9f : hc / hz;
            w.bend = clampf (b.dial[6], -100, 100) * 0.01f; w.sync = std::min (clampf (b.dial[7], 1, 16), std::max (1.0f, 0.7f * (float) w.partials)); w.fold = clampf (b.dial[8], 0, 100) * 0.01f; w.phase = clampf (b.dial[9], 0, 360) / 360.0f; w.tilt = clampf (b.dial[10], -12, 12); w.odd = clampf (b.dial[11], -100, 100) * 0.01f;
            w.second = (int) (clampf (b.opt[2], 0, 4) + 0.5f); w.ratio = std::max (1, (int) (clampf (b.opt[3], 0, 8) + 0.5f)); const float am = clampf (b.opt[6], 0, 100) * 0.01f; w.amount = am > 0 ? am : 0.5f; w.hard = b.opt[5] >= 0.5f;
            return w;
        }
        static bool differs (const Want& a, const Want& b)
        {
            auto d = [] (float x, float y, float e) { return std::fabs (x - y) > e; };
            return a.source != b.source || a.partials != b.partials || a.second != b.second || a.ratio != b.ratio || a.spectral != b.spectral || a.hard != b.hard || d (a.frame, b.frame, 1.0e-4f) || d (a.morph, b.morph, 5.0e-4f) || d (a.low, b.low, 0.01f)
                || d (a.high, b.high, 0.002f * std::min (a.high, b.high)) || d (a.bend, b.bend, 5.0e-4f) || d (a.sync, b.sync, 1.0e-3f) || d (a.fold, b.fold, 5.0e-4f) || d (a.tilt, b.tilt, 0.01f) || d (a.odd, b.odd, 1.0e-3f) || d (a.amount, b.amount, 1.0e-3f)
                || (a.warps() && d (a.phase, b.phase, 5.0e-4f));
        }

        static float foldOne (float v, float a, bool hard)
        {
            const float u = v * 2.6f, g = u * (1 + 5 * a); float y;
            if (hard) { float t = g * 0.25f + 64; t -= (float) (int) t; y = t < 0.25f ? 4 * t : t < 0.75f ? 2 - 4 * t : 4 * t - 4; } else y = osc::sin1 (g * 0.25f);
            return (u + (y - u) * std::min (1.0f, a * 6)) / 2.6f;
        }
        // where point p of the new cycle reads the old one, for a bend of -1..1; both ends stay where they are
        struct Bender
        {
            float b, c, d, k; bool hard, on;
            Bender (float amount, bool h) : b (amount), c (4.6f * amount), d (0), k (0.5f - 0.46f * amount), hard (h), on (std::fabs (amount) > 0.002f) { if (on) d = 1.0f / (osc::exp2f_ (c * 1.4426950f) - 1); }
            float next = 1, ratio = 1; int at = 0;
            void every (float step) { ratio = osc::exp2f_ (step * c * 1.4426950f); at = 0; }                      // for equal steps from 0: one multiplication each
            float step (float p) { if (! on || hard) return (*this) (p); if ((at & 63) == 0) next = osc::exp2f_ (p * c * 1.4426950f); ++at; const float v = (next - 1) * d; next *= ratio; return osc::clampf (v, 0, 1); }
            float operator() (float p) const { return ! on ? p : hard ? (p < k ? 0.5f * p / k : 0.5f + 0.5f * (p - k) / (1 - k)) : (osc::exp2f_ (p * c * 1.4426950f) - 1) * d; }
        };
        template <class Read> static float synced (const Read& rd, float q, float s, bool hard)       // soft: the end of the cycle melts into the start of the next
        {
            float v = rd (q * s); if (! hard && s > 1.001f && q > 0.86f) v += (rd ((q - 1) * s + 32) - v) * osc::smooth01 ((q - 0.86f) / 0.14f); return v;
        }

        void make (Cycle& c, const Want& w)
        {
            float A[kRow], B[kRow]; const auto& hp = help(); const int H = w.partials; c.inside = w.warps();
            if (! c.inside) src.mix (w.frame, w.morph, w.spectral, H, A, B);
            else
            {
                int N = 512; while (N < 5 * H && N < kMaxN) N <<= 1; const int Hb = std::max (8, std::min (std::min ((int) CodexTable::kPartials, N / 4), (int) (0.45f * (float) N / w.sync))), skip = kMaxN / N;
                src.mix (w.frame, w.morph, w.spectral, Hb, A, B); double e0 = 0, e1 = 0; for (int h = 1; h <= Hb; ++h) { e0 += A[h] * A[h] + B[h] * B[h]; const float u = hp.up[(size_t) (h * skip)]; A[h] *= u; B[h] *= u; }
                c.n = N; osc::toWave<2048> (A, B, Hb, c.w.data() + 1, N); c.close(); float y[kMaxN]; const float in = 1.0f / (float) N, phase = w.phase;   // the cycle's own array holds the unwarped wave meanwhile
                { Bender bend (w.bend, w.hard); bend.every (in); auto rd = [&] (float p) { return c.quick (p + phase); }; const bool fo = w.fold > 0.002f; for (int i = 0; i < N; ++i) { float v = synced (rd, bend.step ((float) i * in), w.sync, w.hard); y[i] = fo ? foldOne (v, w.fold, w.hard) : v; } }
                if (w.second > 0)
                {
                    float z[kMaxN]; std::memcpy (z, y, sizeof (float) * (size_t) N); const float am = w.amount;
                    auto rd = [&] (float p) { const float q = (p + 4) * (float) N; int i = (int) q; const float f = q - (float) i; i &= N - 1; const float a = z[(i - 1) & (N - 1)], b = z[i], d = z[(i + 1) & (N - 1)], e = z[(i + 2) & (N - 1)]; return b + 0.5f * f * (d - a + f * (2 * a - 5 * b + 4 * d - e + f * (3 * (b - d) + e - a))); };
                    if (w.second == 1) { Bender bend (am, w.hard); bend.every (in); for (int i = 0; i < N; ++i) y[i] = rd (bend.step ((float) i * in)); }
                    else if (w.second == 2) for (int i = 0; i < N; ++i) y[i] = synced (rd, (float) i * in, 1 + 5 * am, w.hard);
                    else if (w.second == 3) for (int i = 0; i < N; ++i) y[i] = foldOne (z[i], am, w.hard);
                    else for (int i = 0; i < N; ++i) { const float p = (float) i * in; y[i] = rd (p + 0.9f * am * osc::sin1 ((float) w.ratio * p)); }
                }
                osc::toPartials<2048> (y, N, A, B, H); for (int h = 1; h <= std::min (H, N / 2 - 1); ++h) e1 += A[h] * A[h] + B[h] * B[h];
                const float g = e1 > 1.0e-9 ? std::min (4.0f, (float) std::sqrt (e0 / e1)) : 0.0f; for (int h = 1; h <= H; ++h) { A[h] *= g; B[h] *= g; }
            }
            // the spectrum dials
            if (std::fabs (w.tilt) > 0.005f)
            {
                double e0 = 0, e1 = 0; const float s = w.tilt / 6.0206f; for (int h = 1; h <= H; ++h) { e0 += A[h] * A[h] + B[h] * B[h]; const float g = osc::exp2f_ (s * hp.lg[(size_t) h]); A[h] *= g; B[h] *= g; e1 += (double) A[h] * A[h] + (double) B[h] * B[h]; }
                const float g = e1 > 1.0e-12 ? (float) std::sqrt (e0 / e1) : 0.0f; for (int h = 1; h <= H; ++h) { A[h] *= g; B[h] *= g; }
            }
            if (std::fabs (w.odd) > 0.0005f) { const float go = w.odd > 0 ? 1 - w.odd : 1.0f, ge = w.odd < 0 ? 1 + w.odd : 1.0f; for (int h = 1; h <= H; ++h) { const float g = h & 1 ? go : ge; A[h] *= g; B[h] *= g; } }
            if (w.low > 0.005f) for (int h = 1; h <= H; ++h) { float g; if (w.hard) g = osc::clampf ((float) h - w.low + 1, 0, 1); else { const float r = w.low / (float) h, q = r * r; g = 1 / std::sqrt (1 + q * q * q * q); } A[h] *= g; B[h] *= g; }
            if (w.high < 1.0e8f) for (int h = 1; h <= H; ++h) { float g; if (w.hard) g = osc::clampf (w.high - (float) h + 1, 0, 1); else { const float r = (float) h / w.high, q = r * r; g = 1 / std::sqrt (1 + q * q * q * q); } A[h] *= g; B[h] *= g; }
            int n = 256; while (n < 12 * H && n < kMaxN) n <<= 1; const int skip = kMaxN / n; for (int h = 1; h <= H; ++h) { const float u = hp.up[(size_t) (h * skip)]; A[h] *= u; B[h] *= u; }
            c.n = n; osc::toWave<2048> (A, B, H, c.w.data() + 1, n); float pk = 0; for (int i = 1; i <= n; ++i) pk = std::max (pk, std::fabs (c.w[(size_t) i]));
            if (! (pk < 0.6f)) { const float g = pk < 1.0e6f ? 0.6f / pk : 0.0f; for (int i = 1; i <= n; ++i) c.w[(size_t) i] = g > 0 ? c.w[(size_t) i] * g : 0.0f; }
            c.close();
        }

        void pickSource (int i)
        {
            if (i == srcTable && (src.table || src.drawn)) return;
            Source s; s.pick (ld, i == kDrawn && ! drawnOk ? 0 : i);
            if (s.table || s.drawn) { src = s; srcTable = i; return; }
            if (i >= 0 && i < kTables) codex::bank().wanted[(size_t) i].store (true, std::memory_order_relaxed);        // asked for; the old one plays on
            if (! src.table && ! src.drawn) src.pick (nullptr, 0);
        }

        double sr = 48000; int os = 2, hop = 128, fadeLen = 120; NoteInfo info; const LayerData* ld = nullptr; osc::Rng rng; osc::Wander wander; osc::Life life; osc::Tap tap; osc::Down down; osc::UpFm up; osc::FmGuard guard;
        Cycle cyc[2]; Source src; Want made;
    };

    inline std::shared_ptr<const void> analyseCodex (const Recording& r)
    {
        const int len = (int) r.L.size(); if (len < 64 || ! (r.sr > 1000)) return {};
        std::vector<float> m ((size_t) len); for (int i = 0; i < len; ++i) { const float v = r.R.size() == r.L.size() ? 0.5f * (r.L[(size_t) i] + r.R[(size_t) i]) : r.L[(size_t) i]; m[(size_t) i] = v > -100 && v < 100 ? v : 0.0f; }
        auto at = [&] (double p) { const int i = (int) std::floor (p); if (i < 1 || i + 2 >= len) return i >= 0 && i < len ? m[(size_t) i] : 0.0f; const float f = (float) (p - i), a = m[(size_t) i - 1], b = m[(size_t) i], c = m[(size_t) i + 1], d = m[(size_t) i + 2]; return b + 0.5f * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a))); };
        // A wavetable file (whole frames of 2048 samples, as Serum writes them) is read frame for frame: no pitch guess, no windows, no turning.
        if (len % 2048 == 0 && len / 2048 <= 256)
        {
            const int F = len / 2048; bool table = true;
            if (F > 1)          // neighbours in a wavetable look alike; an ordinary recording that happens to be this long does not
            {
                std::vector<float> alike; for (int f = 1; f < F; ++f) { const float *a = m.data() + (size_t) (f - 1) * 2048, *b = m.data() + (size_t) f * 2048; double ab = 0, aa = 0, bb = 0; for (int i = 0; i < 2048; ++i) { ab += (double) a[i] * b[i]; aa += (double) a[i] * a[i]; bb += (double) b[i] * b[i]; } if (aa > 1.0e-9 && bb > 1.0e-9) alike.push_back ((float) (ab / std::sqrt (aa * bb))); }
                std::sort (alike.begin(), alike.end()); table = ! alike.empty() && alike[alike.size() / 2] > 0.7f;
            }
            if (table)
            {
                auto t = std::make_shared<CodexTable>(); t->setFrames (F); std::vector<float> A ((size_t) CodexTable::kRow), B (A.size()); int have = -1;
                for (int f = 0; f < F; ++f) { std::fill (A.begin(), A.end(), 0.0f); std::fill (B.begin(), B.end(), 0.0f); osc::toPartials<1024> (m.data() + (size_t) f * 2048, 2048, A.data(), B.data(), CodexTable::kPartials); t->put (f, A.data(), B.data()); if (have < 0 && t->gain[(size_t) f] > 0) have = f; }
                if (have >= 0) { t->fillGaps (have); return std::static_pointer_cast<const void> (std::shared_ptr<const CodexTable> (t)); }
            }
        }
        // period at a place, by the average difference (YIN); 0 when there is no clear pitch
        const int lagLo = std::max (8, (int) (r.sr / 1500)), lagHi = std::min (len / 3, (int) (r.sr / 40));
        auto period = [&] (int c, double hint) -> double
        {
            int lo = lagLo, hi = lagHi; if (hint > 0) { lo = std::max (4, (int) (hint * 0.85)); hi = std::min (len / 3, (int) (hint * 1.18) + 2); } if (hi - lo < 3) return 0;
            const int win = std::min (len - hi - 1, hint > 0 ? (int) (hint * 2) : hi); if (win < 32) return 0; const int s0 = std::max (0, std::min (len - win - hi - 1, c - (win + hi) / 2)), step = std::max (1, win / 512);
            std::vector<double> d ((size_t) (hi - lo + 1)); double run = 0; int n = 0; double best = 1e9; int bi = -1;
            for (int l = lo; l <= hi; ++l) { double s = 0; for (int i = 0; i < win; i += step) { const double q = m[(size_t) (s0 + i)] - m[(size_t) (s0 + i + l)]; s += q * q; } run += s; ++n; d[(size_t) (l - lo)] = run > 0 ? s * n / run : 1; }
            for (int i = 1; i + 1 < (int) d.size(); ++i) if (d[(size_t) i] <= d[(size_t) i - 1] && d[(size_t) i] <= d[(size_t) i + 1]) { if (hint <= 0 && d[(size_t) i] < 0.12) { bi = i; best = d[(size_t) i]; break; } else if (d[(size_t) i] < best) { best = d[(size_t) i]; bi = i; } }
            if (bi < 0 || best > 0.45) return 0;
            const double a = d[(size_t) bi - 1], b = d[(size_t) bi], e = d[(size_t) bi + 1], q = a - 2 * b + e; return lo + bi + (std::fabs (q) > 1e-12 ? 0.5 * (a - e) / q : 0);
        };
        double base = r.rootHz > 20 ? r.sr / r.rootHz : 0; if (base <= 0) { std::vector<double> v; for (int k = 1; k < 10; ++k) if (const double p = period (len * k / 10, 0); p > 0) v.push_back (p); if (v.size() >= 3) { std::sort (v.begin(), v.end()); base = v[v.size() / 2]; } }
        const bool tuned = base > 0; if (! tuned) base = std::min (2048.0, len / 4.0);          // no pitch: plain slices, so the table holds the colour of the noise
        float loud = 0; for (float v : m) loud = std::max (loud, std::fabs (v)); if (loud < 1.0e-5f) return {};
        const double room = 4 * base; const int F = std::max (1, std::min (128, (int) ((len - room) / (0.5 * base)))); auto t = std::make_shared<CodexTable>(); t->setFrames (F);
        constexpr int N = 8192; std::vector<float> x ((size_t) N), P ((size_t) (4 * CodexTable::kRow + 4)), Q (P.size()), A ((size_t) CodexTable::kRow), B (A.size()); double last = base; int have = -1;
        for (int f = 0; f < F; ++f)
        {
            const double c = 2 * base + (len - room) * (F > 1 ? (double) f / (F - 1) : 0.5); double p = tuned ? period ((int) c, last) : base; if (p <= 0) p = last; else last = 0.5 * (last + p);
            // four periods under a smooth window: every fourth line is a partial, the rest is noise between them and is left out
            float pk = 0; for (int i = 0; i < N; ++i) { const float v = at (c + ((double) i / N - 0.5) * 4 * p); pk = std::max (pk, std::fabs (v)); x[(size_t) i] = v * (float) (0.5 - 0.5 * std::cos (2 * osc::kPi * i / N)); }
            const int most = std::min ((int) CodexTable::kPartials, (int) (0.48 * p)); std::fill (A.begin(), A.end(), 0.0f); std::fill (B.begin(), B.end(), 0.0f); if (pk < 0.003f * loud) { continue; }
            osc::toPartials<4096> (x.data(), N, P.data(), Q.data(), std::min (4 * most, 4095));
            const double turn = std::atan2 ((double) P[4], (double) Q[4]);                       // all frames start where their first partial does, so they fade into each other without holes
            for (int h = 1; h <= most && 4 * h < 4096; ++h) { const double a = P[(size_t) (4 * h)], b = Q[(size_t) (4 * h)], cs = std::cos (h * turn), sn = std::sin (h * turn); A[(size_t) h] = (float) (a * cs - b * sn); B[(size_t) h] = (float) (b * cs + a * sn); }
            t->put (f, A.data(), B.data()); if (have < 0) have = f;
        }
        if (have < 0) return {};
        t->fillGaps (have);
        return std::static_pointer_cast<const void> (std::shared_ptr<const CodexTable> (t));
    }
}
