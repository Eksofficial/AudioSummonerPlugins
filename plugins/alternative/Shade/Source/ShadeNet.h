#pragma once

// Shade's chord listener (plain C++): Basic Pitch, Spotify's small note model (Apache 2.0, Copyright 2022 Spotify AB),
// run by hand. A constant-Q spectrum, stacked at its harmonics, through six small convolutions; then notes are read
// off its two maps (which pitches sound, where they start) with the model's own rules.
// About two seconds of sound at a time; off the audio thread only.

#include "ShadeAnalyze.h"
#include "ShadeNetData.h"

namespace shd
{
    namespace net
    {
        constexpr double kSr = 22050.0;
        constexpr int kHop256 = 256, kWindow = 43844, kFrames = 172, kBins = 309, kContour = 264, kKeys = 88, kTrim = 15;

        struct Map
        {
            int c = 0, h = 0, w = 0;
            std::vector<float> v;
            Map() = default;
            Map (int c_, int h_, int w_) : c (c_), h (h_), w (w_), v ((size_t) c_ * (size_t) h_ * (size_t) w_, 0.0f) {}
            float* row (int ci, int y) { return &v[((size_t) ci * (size_t) h + (size_t) y) * (size_t) w]; }
            const float* row (int ci, int y) const { return &v[((size_t) ci * (size_t) h + (size_t) y) * (size_t) w]; }
        };

        // cross-correlation as ONNX does it: weights [out, in, kh, kw], stride 1 in time, `sw` across pitch
        inline Map conv (const Map& in, int cout, int kh, int kw, int pt, int pl, int sw, int wout, const float* weights, const float* bias)
        {
            Map out (cout, in.h, wout);
            std::vector<float> line ((size_t) wout * (size_t) sw + (size_t) kw);
            for (int co = 0; co < cout; ++co)
            {
                for (int y = 0; y < in.h; ++y) std::fill (out.row (co, y), out.row (co, y) + wout, bias[co]);
                for (int ci = 0; ci < in.c; ++ci)
                    for (int dy = 0; dy < kh; ++dy)
                        for (int dx = 0; dx < kw; ++dx)
                        {
                            const float wv = weights[(((size_t) co * (size_t) in.c + (size_t) ci) * (size_t) kh + (size_t) dy) * (size_t) kw + (size_t) dx];
                            const int off = dx - pl;
                            const int x0 = off < 0 ? (-off + sw - 1) / sw : 0;
                            const int x1 = std::min (wout, (in.w - off + sw - 1) / sw);
                            for (int y = 0; y < in.h; ++y)
                            {
                                const int iy = y + dy - pt;
                                if (iy < 0 || iy >= in.h) continue;
                                const float* a = in.row (ci, iy);
                                float* o = out.row (co, y);
                                if (sw == 1) { const float* s = a + off; for (int x = x0; x < x1; ++x) o[x] += wv * s[x]; }
                                else for (int x = x0; x < x1; ++x) o[x] += wv * a[x * sw + off];
                            }
                        }
            }
            return out;
        }

        inline void relu (Map& m) { for (auto& v : m.v) v = std::max (0.0f, v); }
        inline void sigmoid (Map& m) { for (auto& v : m.v) v = 1.0f / (1.0f + std::exp (-v)); }

        inline std::vector<float> reflectPad (const std::vector<float>& x, int pad)
        {
            const int n = (int) x.size();
            std::vector<float> out ((size_t) (n + 2 * pad));
            for (int i = 0; i < n + 2 * pad; ++i) { int j = i - pad; if (j < 0) j = -j; if (j >= n) j = 2 * n - 2 - j; out[(size_t) i] = x[(size_t) j]; }
            return out;
        }

        inline float dot (const float* a, const float* b)
        {
            float s[8] = {};
            for (int i = 0; i < 256; i += 8) for (int k = 0; k < 8; ++k) s[k] += a[i + k] * b[i + k];
            return s[0] + s[1] + s[2] + s[3] + s[4] + s[5] + s[6] + s[7];
        }

        // one window of sound -> 172 frames of: notes[88], onsets[88]
        inline void run (const float* window, std::vector<float>& notes, std::vector<float>& onsets, const std::atomic<bool>* cancel)
        {
            using namespace netdata;
            // the constant-Q spectrum, an octave at a time from the top, halving the rate between
            std::vector<float> power ((size_t) kFrames * 324, 0.0f);
            std::vector<float> x (window, window + kWindow);
            for (int oct = 0; oct < 9; ++oct)
            {
                const auto padded = reflectPad (x, 128);
                const int stride = 256 >> oct, base = (8 - oct) * 36;
                for (int t = 0; t < kFrames; ++t)
                {
                    const float* s = &padded[(size_t) t * (size_t) stride];
                    for (int k = 0; k < 36; ++k)
                    {
                        const float a = dot (s, cqtCos + k * 256), b = dot (s, cqtSin + k * 256);
                        power[(size_t) t * 324 + (size_t) (base + k)] = a * a + b * b;
                    }
                }
                if (oct == 8) break;
                std::vector<float> z (x.size() + 254, 0.0f);
                std::copy (x.begin(), x.end(), z.begin() + 127);
                std::vector<float> half ((z.size() - 256) / 2 + 1);
                for (size_t i = 0; i < half.size(); ++i) half[i] = dot (&z[2 * i], netdata::halve);
                x.swap (half);
                if (stopped (cancel)) return;
            }
            Map level (1, kFrames, kBins);
            float lo = 1.0e30f, hi = -1.0e30f;
            for (int t = 0; t < kFrames; ++t)
                for (int b = 0; b < kBins; ++b)
                {
                    const float s = cqtScale[b];
                    const float db = 10.0f * std::log10 (power[(size_t) t * 324 + (size_t) (b + 15)] * s * s + 1.0e-10f);
                    level.row (0, t)[b] = db;
                    lo = std::min (lo, db); hi = std::max (hi, db);
                }
            const float span = hi - lo;
            for (auto& v : level.v) v = (span == 0.0f ? 0.0f : (v - lo) / span) * normGain + normOffset;

            // stacked at the harmonics: half, 1, 2, 3, 4, 5, 6, 7 times the pitch
            const int shift[8] = { -36, 0, 36, 57, 72, 84, 93, 101 };
            Map stack (8, kFrames, kContour);
            for (int h = 0; h < 8; ++h)
                for (int t = 0; t < kFrames; ++t)
                    for (int b = 0; b < kContour; ++b)
                    {
                        const int from = b + shift[h];
                        stack.row (h, t)[b] = from >= 0 && from < kBins ? level.row (0, t)[from] : 0.0f;
                    }

            auto a = conv (stack, 8, 3, 39, 1, 19, 1, kContour, contourA, contourABias);
            relu (a);
            if (stopped (cancel)) return;
            auto contour = conv (a, 1, 5, 5, 2, 2, 1, kContour, contourB, contourBBias);
            sigmoid (contour);
            auto b = conv (contour, 32, 7, 7, 3, 2, 3, kKeys, noteA, noteABias);
            relu (b);
            if (stopped (cancel)) return;
            auto note = conv (b, 1, 7, 3, 3, 1, 1, kKeys, noteB, noteBBias);
            sigmoid (note);
            auto c = conv (stack, 32, 5, 5, 2, 1, 3, kKeys, onsetIn, onsetInBias);
            relu (c);
            Map both (33, kFrames, kKeys);
            std::copy (note.v.begin(), note.v.end(), both.v.begin());
            std::copy (c.v.begin(), c.v.end(), both.v.begin() + (long) note.v.size());
            auto on = conv (both, 1, 3, 3, 1, 1, 1, kKeys, onsetOut, onsetOutBias);
            sigmoid (on);
            notes = std::move (note.v);
            onsets = std::move (on.v);
        }

        // the whole take (at 22.05 kHz), in overlapping windows
        struct Maps { int frames = 0; std::vector<float> note, onset; };

        inline Maps listen (const float* y, int n, const std::atomic<bool>* cancel)
        {
            const int overlap = 2 * kTrim * kHop256, hop = kWindow - overlap;
            std::vector<float> x ((size_t) (n + overlap / 2), 0.0f);
            std::copy (y, y + n, x.begin() + overlap / 2);
            Maps m;
            std::vector<float> win ((size_t) kWindow), note, on;
            for (int at = 0; at < (int) x.size(); at += hop)
            {
                std::fill (win.begin(), win.end(), 0.0f);
                std::copy (x.begin() + at, x.begin() + std::min ((int) x.size(), at + kWindow), win.begin());
                run (win.data(), note, on, cancel);
                if (stopped (cancel)) return {};
                m.note.insert (m.note.end(), note.begin() + kTrim * kKeys, note.end() - kTrim * kKeys);
                m.onset.insert (m.onset.end(), on.begin() + kTrim * kKeys, on.end() - kTrim * kKeys);
            }
            const int want = (int) std::floor (n * (86.0 / kSr));
            m.frames = std::min (want, (int) (m.note.size() / kKeys));
            m.note.resize ((size_t) m.frames * kKeys);
            m.onset.resize ((size_t) m.frames * kKeys);
            return m;
        }

        inline double frameTime (int i)
        {
            const double offset = (kHop256 / kSr) * (kFrames - (double) kWindow / kHop256) + 0.0018;
            return i * (double) kHop256 / kSr - offset * (i / kFrames);
        }
    }

    struct ChordSettings { float onset = 0.7f, frame = 0.3f; int minLen = 8; };
    struct ChordNote { double start, end; int midi; float level; };

    // The model's note rules (without its second pass over left-over energy).
    inline std::vector<ChordNote> readNotes (const net::Maps& m, const ChordSettings& s)
    {
        constexpr int K = net::kKeys;
        const int T = m.frames;
        std::vector<ChordNote> out;
        if (T < 3) return out;
        std::vector<float> diff ((size_t) T * K, 0.0f), on (m.onset);
        float maxOn = 0.0f, maxDiff = 0.0f;
        for (float v : m.onset) maxOn = std::max (maxOn, v);
        for (int t = 2; t < T; ++t)
            for (int k = 0; k < K; ++k)
            {
                const float f = m.note[(size_t) t * K + (size_t) k];
                const float d = std::max (0.0f, std::min (f - m.note[(size_t) (t - 1) * K + (size_t) k], f - m.note[(size_t) (t - 2) * K + (size_t) k]));
                diff[(size_t) t * K + (size_t) k] = d;
                maxDiff = std::max (maxDiff, d);
            }
        if (maxDiff > 0.0f) for (size_t i = 0; i < on.size(); ++i) on[i] = std::max (on[i], maxOn * diff[i] / maxDiff);
        std::vector<float> left (m.note);
        for (int t = T - 2; t >= 1; --t)                 // backwards in time, as the model's own rules do
            for (int k = K - 1; k >= 0; --k)
            {
                const float v = on[(size_t) t * K + (size_t) k];
                if (! (v >= s.onset && v > on[(size_t) (t - 1) * K + (size_t) k] && v > on[(size_t) (t + 1) * K + (size_t) k])) continue;
                int i = t + 1, quiet = 0;
                while (i < T - 1 && quiet < 11) { quiet = left[(size_t) i * K + (size_t) k] < s.frame ? quiet + 1 : 0; ++i; }
                i -= quiet;
                if (i - t <= s.minLen) continue;
                double sum = 0.0;
                for (int j = t; j < i; ++j)
                {
                    left[(size_t) j * K + (size_t) k] = 0.0f;
                    if (k < K - 1) left[(size_t) j * K + (size_t) k + 1] = 0.0f;
                    if (k > 0) left[(size_t) j * K + (size_t) k - 1] = 0.0f;
                    sum += m.note[(size_t) j * K + (size_t) k];
                }
                out.push_back ({ net::frameTime (t), net::frameTime (i), k + 21, (float) (sum / (i - t)) });
            }
        std::sort (out.begin(), out.end(), [] (const ChordNote& a, const ChordNote& b) { return a.start != b.start ? a.start < b.start : a.midi < b.midi; });
        return out;
    }
}
