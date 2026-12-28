#pragma once

// Glacier's convolver. Plain C++, no allocation after prepare().
//
// Two stages: the first 4096 samples of the ice in blocks of 128 (the latency),
// the rest in blocks of 2048 whose work is spread over the sixteen short blocks
// before it is needed. The ice is held in two banks: a change is rendered into the
// spare one a little at a time and then faded in over one long block.
//
// Left goes in as the real part and right as the imaginary part: the ice is real,
// so one complex convolution gives both.
#include "SkDsp.h"
#include <complex>
#include <cstring>
#include <vector>

namespace glacier
{
    using cf = std::complex<float>;

    struct Fft
    {
        int n = 0;
        std::vector<cf> tw;
        std::vector<uint32_t> rev;
        void init (int size)
        {
            n = size; tw.resize ((size_t) n / 2); rev.resize ((size_t) n);
            for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = cf ((float) std::cos (-sk::twoPi * i / n), (float) std::sin (-sk::twoPi * i / n));
            int bits = 0; while ((1 << bits) < n) ++bits;
            for (int i = 0; i < n; ++i) { uint32_t r = 0; for (int b = 0; b < bits; ++b) r |= ((uint32_t) (i >> b) & 1u) << (bits - 1 - b); rev[(size_t) i] = r; }
        }
        void run (cf* x, bool inverse) const
        {
            for (int i = 0; i < n; ++i) if ((int) rev[(size_t) i] > i) std::swap (x[i], x[rev[(size_t) i]]);
            for (int len = 2; len <= n; len <<= 1)
            {
                const int half = len / 2, step = n / len;
                for (int i = 0; i < n; i += len)
                    for (int k = 0; k < half; ++k)
                    {
                        const cf w = tw[(size_t) (k * step)];
                        const float wr = w.real(), wi = inverse ? -w.imag() : w.imag();
                        cf& a = x[i + k]; cf& b = x[i + k + half];
                        const float br = b.real() * wr - b.imag() * wi, bi = b.real() * wi + b.imag() * wr;
                        b = cf (a.real() - br, a.imag() - bi);
                        a = cf (a.real() + br, a.imag() + bi);
                    }
            }
        }
    };

    static constexpr int kB1 = 128, kN1 = 256, kB2 = 2048, kN2 = 4096, kHeadParts = 2 * kB2 / kB1, kSteps = kB2 / kB1;
    static constexpr int kH1 = kN1 / 2 + 1, kH2 = kN2 / 2 + 1;

    // acc += X * H, where H is the spectrum of a real signal (only its first half kept)
    inline void mac (cf* acc, const cf* x, const cf* h, int n)
    {
        float* a = reinterpret_cast<float*> (acc);
        const float* xx = reinterpret_cast<const float*> (x);
        const float* hh = reinterpret_cast<const float*> (h);
        const int half = n / 2;
        for (int k = 0; k <= half; ++k)
        {
            const float xr = xx[2 * k], xi = xx[2 * k + 1], hr = hh[2 * k], hi = hh[2 * k + 1];
            a[2 * k] += xr * hr - xi * hi; a[2 * k + 1] += xr * hi + xi * hr;
        }
        for (int k = half + 1; k < n; ++k)
        {
            const float xr = xx[2 * k], xi = xx[2 * k + 1], hr = hh[2 * (n - k)], hi = -hh[2 * (n - k) + 1];
            a[2 * k] += xr * hr - xi * hi; a[2 * k + 1] += xr * hi + xi * hr;
        }
    }

    struct Bank
    {
        std::vector<float> ir;               // the ice itself (Freeze reads it)
        std::vector<cf> head, tail;          // its spectra
        int len = 0, headParts = 0, tailParts = 0;
        float gain = 0.0f;                   // to unit energy
    };

    class Convolver
    {
    public:
        void prepare (double sr, double maxSeconds)
        {
            maxLen = (int) (maxSeconds * sr);
            maxTail = std::max (1, (maxLen - kHeadParts * kB1 + kB2 - 1) / kB2);
            f1.init (kN1); f2.init (kN2);
            for (auto& b : bank)
            {
                b.ir.assign ((size_t) maxLen, 0.0f);
                b.head.assign ((size_t) (kHeadParts * kH1), cf());
                b.tail.assign ((size_t) (maxTail * kH2), cf());
                b.len = b.headParts = b.tailParts = 0; b.gain = 0;
            }
            fdl1.assign ((size_t) (kHeadParts * kN1), cf());
            fdl2.assign ((size_t) (maxTail * kN2), cf());
            for (auto* v : { &w1, &a1 }) v->assign (kN1, cf());
            w2.assign (kN2, cf()); part.assign (kN2, cf());
            for (auto& v : a2) v.assign (kN2, cf());
            for (auto& v : tailOut) v.assign (kB2, cf());
            in1.assign (kB1, cf()); prev1.assign (kB1, cf()); out1.assign (kB1, cf());
            in2.assign (kB2, cf()); prev2.assign (kB2, cf());
            cur = 0;
            clear();
        }

        // forgets the sound that went in; the ice stays
        void clear()
        {
            for (auto* v : { &fdl1, &fdl2, &in1, &prev1, &out1, &in2, &prev2, &a2[0], &a2[1], &tailOut[0], &tailOut[1] }) std::fill (v->begin(), v->end(), cf());
            pos = step = 0; at1 = at2 = 0; jobParts = jobDone = 0;
            if (fade != fadeNone) { if (fade == fadeReady || fade >= fadePrimed) cur = 1 - cur; fade = fadeNone; }
        }

        int maxLength() const { return maxLen; }
        const Bank& current() const { return bank[cur]; }
        // the bank a new ice is built into, or nullptr while a fade is running
        Bank* spare() { return fade == fadeNone ? &bank[1 - cur] : nullptr; }
        void swapIn() { fade = fadeReady; }              // fade the spare bank in from the next long block
        void swapNow() { cur = 1 - cur; fade = fadeNone; }   // before any sound: no fade
        bool fading() const { return fade != fadeNone; }

        // partition p of a bank's spectra, from its ir
        void transform (Bank& b, int p)
        {
            const bool isHead = p < b.headParts;
            const int size = isHead ? kB1 : kB2, from = isHead ? p * kB1 : kHeadParts * kB1 + (p - b.headParts) * kB2;
            const int n = 2 * size;
            std::fill (part.begin(), part.begin() + n, cf());
            for (int i = 0; i < size && from + i < b.len; ++i) part[(size_t) i] = cf (b.ir[(size_t) (from + i)] / (float) n, 0.0f);
            (isHead ? f1 : f2).run (part.data(), false);
            cf* dst = isHead ? b.head.data() + (size_t) p * kH1 : b.tail.data() + (size_t) (p - b.headParts) * kH2;
            std::memcpy (dst, part.data(), (size_t) (n / 2 + 1) * sizeof (cf));
        }
        static void layout (Bank& b, int len)
        {
            b.len = len;
            b.headParts = std::min (kHeadParts, (len + kB1 - 1) / kB1);
            b.tailParts = len > kHeadParts * kB1 ? (len - kHeadParts * kB1 + kB2 - 1) / kB2 : 0;
        }

        // one sample in (l, r), one out, kB1 samples late
        inline cf process (float l, float r)
        {
            const cf y = out1[(size_t) pos];
            in1[(size_t) pos] = cf (l, r);
            in2[(size_t) (step * kB1 + pos)] = cf (l, r);
            if (++pos == kB1) { pos = 0; block(); }
            return y;
        }

    private:
        enum { fadeNone = 0, fadeReady, fadePrimed, fadeRunning };

        void headOut (const Bank& b, int latest, std::vector<cf>& dst)
        {
            std::fill (a1.begin(), a1.end(), cf());
            for (int p = 0; p < b.headParts; ++p)
                mac (a1.data(), fdl1.data() + (size_t) ((latest - p + kHeadParts) % kHeadParts) * kN1, b.head.data() + (size_t) p * kH1, kN1);
            f1.run (a1.data(), true);
            for (int i = 0; i < kB1; ++i) dst[(size_t) i] = a1[(size_t) (kB1 + i)] * b.gain;
        }

        void tailWork (int upTo)
        {
            for (; jobDone < std::min (upTo, jobParts); ++jobDone)
            {
                const cf* x = fdl2.data() + (size_t) ((jobLatest - jobDone + maxTail * 2) % maxTail) * kN2;
                for (int k = 0; k < 2; ++k)
                {
                    const Bank& b = bank[k == 0 ? jobBank : 1 - jobBank];
                    if ((k == 0 || jobBoth) && jobDone < b.tailParts) mac (a2[(size_t) k].data(), x, b.tail.data() + (size_t) jobDone * kH2, kN2);
                }
            }
        }

        void block()
        {
            // the short block that has just filled
            at1 = (at1 + 1) % kHeadParts;
            for (int i = 0; i < kB1; ++i) { w1[(size_t) i] = prev1[(size_t) i]; w1[(size_t) (kB1 + i)] = in1[(size_t) i]; prev1[(size_t) i] = in1[(size_t) i]; }
            f1.run (w1.data(), false);
            std::memcpy (fdl1.data() + (size_t) at1 * kN1, w1.data(), kN1 * sizeof (cf));

            // the next kB1 samples of output: the block just taken in, at its place in the long block
            headOut (bank[cur], at1, out1);
            const int off = step * kB1;
            if (fade == fadeRunning)
            {
                headOut (bank[1 - cur], at1, w1);
                for (int i = 0; i < kB1; ++i)
                {
                    const float g = (float) (off + i + 1) / (float) kB2;
                    out1[(size_t) i] = (out1[(size_t) i] + tailOut[0][(size_t) (off + i)]) * (1.0f - g) + (w1[(size_t) i] + tailOut[1][(size_t) (off + i)]) * g;
                }
            }
            else
                for (int i = 0; i < kB1; ++i) out1[(size_t) i] += tailOut[0][(size_t) (off + i)];

            if (++step < kSteps) { if (jobParts > 0) tailWork ((jobParts * step + kSteps - 2) / (kSteps - 1)); return; }

            // a long block has just filled
            step = 0;
            if (fade == fadeRunning) { cur = 1 - cur; fade = fadeNone; }
            // finish the long block that was being worked on: it plays next
            tailWork (jobParts);
            for (int k = 0; k < (jobBoth ? 2 : 1); ++k)
            {
                const Bank& b = bank[k == 0 ? jobBank : 1 - jobBank];
                f2.run (a2[(size_t) k].data(), true);
                for (int i = 0; i < kB2; ++i) tailOut[(size_t) k][(size_t) i] = a2[(size_t) k][(size_t) (kB2 + i)] * b.gain;
            }
            if (fade == fadePrimed) fade = fadeRunning;

            // and start the next one
            at2 = (at2 + 1) % maxTail;
            for (int i = 0; i < kB2; ++i) { w2[(size_t) i] = prev2[(size_t) i]; w2[(size_t) (kB2 + i)] = in2[(size_t) i]; prev2[(size_t) i] = in2[(size_t) i]; }
            f2.run (w2.data(), false);
            std::memcpy (fdl2.data() + (size_t) at2 * kN2, w2.data(), kN2 * sizeof (cf));
            if (fade == fadeReady) fade = fadePrimed;
            jobBank = fade == fadeRunning ? 1 - cur : cur; jobBoth = fade == fadePrimed; jobLatest = at2; jobDone = 0;
            jobParts = std::max (bank[jobBank].tailParts, jobBoth ? bank[1 - jobBank].tailParts : 0);
            for (auto& v : a2) std::fill (v.begin(), v.end(), cf());
        }

        Fft f1, f2;
        Bank bank[2];
        std::vector<cf> fdl1, fdl2, w1, a1, w2, part, in1, prev1, out1, in2, prev2;
        std::vector<cf> a2[2], tailOut[2];
        int maxLen = 0, maxTail = 1, cur = 0, fade = fadeNone, pos = 0, step = 0, at1 = 0, at2 = 0;
        int jobParts = 0, jobDone = 0, jobBank = 0, jobLatest = 0; bool jobBoth = false;
    };
}
