#pragma once

// Ashes: the analysis of a sound (plain C++, no JUCE). Everything is allocated in prepare(); step() does one small
// unit of work (one frame, one table, a few picture columns), so a new sound is read on the audio thread a little at
// a time without allocating, and the window can watch it being written.
//
// Per frame (hop about 5.3 ms at any sample rate):
//  - up to kP sine partials, tracked from frame to frame (a stable slot each, born and dying at zero amplitude),
//    from a 2048-point Hann FFT at 48 kHz (twice and four times that at 96 / 192 kHz), peaks found to a fraction of
//    a bin by a parabola through the log magnitudes;
//  - 32 bands (30 Hz to 16 kHz): their power, and the part the partials do not explain (the noise). Above 700 Hz the
//    power comes from a window a quarter as long, so consonants and attacks stay sharp in time;
//  - the pitch (a harmonic sieve over the partials) and the level.
// After the frames: kPages single-cycle tables (kMips band-limited copies each) across the sound, and its root pitch.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ash
{
    constexpr int kP = 96;            // partial slots
    constexpr int kB = 32;            // bands
    constexpr int kPages = 64, kMips = 7, kTL = 2048, kHarm = 128;
    constexpr int kPicCols = 192, kPicRows = 56, kPicTrk = 12;
    constexpr double kBandLo = 30.0, kBandHi = 16000.0;
    constexpr double kTwoPi = 6.283185307179586;

    inline double bandEdge (int b) { return kBandLo * std::pow (kBandHi / kBandLo, (double) b / (double) kB); }
    inline double bandCentre (int b)   // (worked out once: the voices ask for it every block)
    {
        static const std::array<double, kB> t = [] { std::array<double, kB> c {}; for (int i = 0; i < kB; ++i) c[(size_t) i] = std::sqrt (bandEdge (i) * bandEdge (i + 1)); return c; }();
        return (b >= 0 && b < kB) ? t[(size_t) b] : std::sqrt (bandEdge (b) * bandEdge (b + 1));
    }
    inline double bandOct() { return std::log2 (kBandHi / kBandLo) / (double) kB; }
    // fractional band index of a frequency (centres at integers)
    inline double bandPos (double hz) { return std::log2 (std::max (1.0, hz) / kBandLo) / bandOct() - 0.5; }
    inline double picRowPos (double hz) { return std::log2 (std::max (1.0, hz) / kBandLo) / std::log2 (kBandHi / kBandLo) * (double) kPicRows; }

    //==========================================================================
    class Fft
    {
    public:
        void prepare (int n)
        {
            size = n; bits = 0; while ((1 << bits) < n) ++bits;
            cosT.resize ((size_t) n / 2); sinT.resize ((size_t) n / 2); rev.resize ((size_t) n);
            for (int i = 0; i < n / 2; ++i) { cosT[(size_t) i] = std::cos (kTwoPi * i / n); sinT[(size_t) i] = -std::sin (kTwoPi * i / n); }
            for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
        }
        int n() const { return size; }
        // in place; re/im already in bit-reversed order is not required (done here)
        void forward (double* re, double* im) const
        {
            for (int i = 0; i < size; ++i) { const int r = rev[(size_t) i]; if (r > i) { std::swap (re[i], re[r]); std::swap (im[i], im[r]); } }
            for (int len = 2; len <= size; len <<= 1)
            {
                const int half = len / 2, step = size / len;
                for (int i = 0; i < size; i += len)
                    for (int j = 0; j < half; ++j)
                    {
                        const double wr = cosT[(size_t) (j * step)], wi = sinT[(size_t) (j * step)];
                        const int a = i + j, b = i + j + half;
                        const double tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
                        re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
                    }
            }
        }
    private:
        int size = 0, bits = 0;
        std::vector<double> cosT, sinT; std::vector<int> rev;
    };

    //==========================================================================
    // One analysed sound. Arrays are sized once for the longest sound; `frames` of them are filled.
    struct Sound
    {
        int maxFrames = 0, frames = 0, done = 0;   // frames in this sound, frames analysed
        int hop = 256, len = 0;
        bool tracksReady = false, pagesReady = false, valid = false;
        int pagesDone = 0;                         // tables built (page * kMips + mip)
        double rootHz = 0.0, sr = 48000.0;
        float maxRms = 0.0f;
        std::uint32_t print = 0;                   // fingerprint of the audio it was made from
        std::vector<float> tf, ta;                 // [frame * kP + slot]: Hz, amplitude
        std::vector<float> band, resid;            // [frame * kB + b]: rms (sqrt of power per sample) of the band, and of its noise
        std::vector<float> ld;                     // [frame * kB + b]: log of the band's density (sqrt of power per Hz)
        std::vector<float> f0, conf, rms;          // per frame
        std::vector<float> table;                  // [(page * kMips + mip) * kTL + i]
        std::vector<float> pageGain;               // per page
        // the picture the window draws (filled as the frames are analysed)
        std::vector<std::uint8_t> picSpec;         // [col * kPicRows + row]
        std::vector<std::uint8_t> picTrk;          // [(col * kPicTrk + k) * 2]: row position * 4, level
        std::vector<std::uint8_t> picLoud, picPitch;
        int picCols = 0;                           // columns finished
        int version = 0;                           // bumps when the picture changes

        void allocate (int framesCap)
        {
            maxFrames = framesCap;
            tf.assign ((size_t) framesCap * kP, 0.0f); ta.assign ((size_t) framesCap * kP, 0.0f);
            band.assign ((size_t) framesCap * kB, 0.0f); resid.assign ((size_t) framesCap * kB, 0.0f); ld.assign ((size_t) framesCap * kB, -27.6f);
            f0.assign ((size_t) framesCap, 0.0f); conf.assign ((size_t) framesCap, 0.0f); rms.assign ((size_t) framesCap, 0.0f);
            table.assign ((size_t) kPages * kMips * kTL, 0.0f); pageGain.assign ((size_t) kPages, 0.0f);
            picSpec.assign ((size_t) kPicCols * kPicRows, 0); picTrk.assign ((size_t) kPicCols * kPicTrk * 2, 0);
            picLoud.assign ((size_t) kPicCols, 0); picPitch.assign ((size_t) kPicCols, 0);
        }
        // copy that never allocates if both were allocated the same (a Lock Randomness restart keeps its own, see Dsp)
        bool ready() const { return valid && tracksReady; }
        double seconds() const { return sr > 0.0 ? (double) len / sr : 0.0; }
        double progress() const
        {
            if (! valid) return 0.0;
            const double fp = frames > 0 ? (double) done / (double) frames : 1.0;
            return 0.85 * fp + 0.15 * (double) pagesDone / (double) (kPages * kMips);
        }

        // the log of the sound's spectrum density at a fractional band position (bandPos), in frame fr
        inline float logDensity (int fr, double bpos) const
        {
            const double bp = std::clamp (bpos, 0.0, (double) (kB - 1));
            const int b0 = std::min (kB - 2, (int) bp); const float t = (float) (bp - b0);
            const float* L = &ld[(size_t) fr * kB];
            return L[b0] + (L[b0 + 1] - L[b0]) * t;
        }
    };

    //==========================================================================
    class Analyzer
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const int k = sr > 100000.0 ? 4 : (sr > 50000.0 ? 2 : 1);
            n = 2048 * k; ns = n / 4; hop = n / 8;
            fftL.prepare (n); fftS.prepare (ns); fftT.prepare (kTL);
            winL.resize ((size_t) n); winS.resize ((size_t) ns);
            sumW = 0.0; sumW2 = 0.0;
            for (int i = 0; i < n; ++i) { winL[(size_t) i] = 0.5 - 0.5 * std::cos (kTwoPi * (i + 0.5) / n); sumW += winL[(size_t) i]; sumW2 += winL[(size_t) i] * winL[(size_t) i]; }
            sumWs2 = 0.0;
            for (int i = 0; i < ns; ++i) { winS[(size_t) i] = 0.5 - 0.5 * std::cos (kTwoPi * (i + 0.5) / ns); sumWs2 += winS[(size_t) i] * winS[(size_t) i]; }
            re.assign ((size_t) n, 0.0); im.assign ((size_t) n, 0.0); pw.assign ((size_t) n / 2 + 1, 0.0); db.assign ((size_t) n / 2 + 1, 0.0);
            rs.assign ((size_t) ns, 0.0); is.assign ((size_t) ns, 0.0);
            tr.assign ((size_t) kTL, 0.0); ti.assign ((size_t) kTL, 0.0);
            buildBandWeights (n, wL); buildBandWeights (ns, wS);
            for (int b = 0; b < kB; ++b) bandWidth[(size_t) b] = bandEdge (b + 1) - bandEdge (b);
            // fixed table phases, the same for every page so neighbouring pages morph without cancelling
            std::uint32_t s = 0x2545f491u;
            for (int h = 0; h < kHarm + 1; ++h) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; phase[(size_t) h] = kTwoPi * (double) (s >> 8) / 16777216.0; }
            phase[1] = 0.0;
            peaks.reserve (4096);
            f0Hist.assign ((size_t) 0, 0.0f); f0Hist.reserve (65536);
        }

        int framesFor (int lenSamples) const { return lenSamples / hop + 2; }
        int hopSize() const { return hop; }

        // Begin a new sound (no allocation: the Sound was allocated for the longest one).
        void start (Sound& s, const float* audio, int lenSamples, std::uint32_t print)
        {
            src = audio; len = std::max (0, lenSamples);
            s.sr = sr; s.hop = hop; s.len = len; s.print = print;
            s.frames = std::min (s.maxFrames, framesFor (len));
            s.done = 0; s.pagesDone = 0; s.tracksReady = false; s.pagesReady = false; s.valid = len > 64 && s.frames > 0;
            s.rootHz = 0.0; s.maxRms = 0.0f; s.picCols = 0; ++s.version;
            std::fill (s.picSpec.begin(), s.picSpec.end(), (std::uint8_t) 0);
            std::fill (s.picTrk.begin(), s.picTrk.end(), (std::uint8_t) 0);
            std::fill (s.picLoud.begin(), s.picLoud.end(), (std::uint8_t) 0);
            std::fill (s.picPitch.begin(), s.picPitch.end(), (std::uint8_t) 0);
            prevF.fill (0.0f); prevA.fill (0.0f); deadFor.fill (1000);
            colAcc.fill (0.0f); colTrkF.fill (0.0f); colTrkA.fill (0.0f);
            colLoud = 0.0f; colPitch = 0.0f; colCount = 0;
            voicedCount = 0;
        }

        // One unit of work; false once the sound is fully read (or there is none).
        bool step (Sound& s)
        {
            if (! s.valid) return false;
            if (s.done < s.frames) { analyseFrame (s, s.done); ++s.done; if (s.done == s.frames) finishTracks (s); return true; }
            if (s.pagesDone < kPages * kMips) { buildTable (s, s.pagesDone / kMips, s.pagesDone % kMips); ++s.pagesDone; if (s.pagesDone == kPages * kMips) { s.pagesReady = true; ++s.version; } return true; }
            return false;
        }

        void runAll (Sound& s) { while (step (s)) {} }
        // the same sound now lives at another address (the memory was swapped in again)
        void repoint (const float* a) { src = a; }

    private:
        struct Peak { float f, a; };
        struct BinW { int k; float w; };

        // per band, the bins (and the share of each bin's width) that fall inside it
        void buildBandWeights (int size, std::array<std::vector<BinW>, kB>& w)
        {
            const double df = sr / size;
            for (int b = 0; b < kB; ++b)
            {
                w[(size_t) b].clear();
                const double lo = bandEdge (b), hi = bandEdge (b + 1);
                for (int k = 1; k < size / 2; ++k)
                {
                    const double bl = (k - 0.5) * df, bh = (k + 0.5) * df;
                    const double ov = std::min (hi, bh) - std::max (lo, bl);
                    if (ov > 0.0) w[(size_t) b].push_back ({ k, (float) (ov / df) });
                }
            }
        }

        void analyseFrame (Sound& s, int fr)
        {
            const int c = fr * hop;
            // ---- long window
            double e2 = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const int j = c - n / 2 + i;
                const double x = (j >= 0 && j < len) ? (double) src[j] : 0.0;
                re[(size_t) i] = x * winL[(size_t) i]; im[(size_t) i] = 0.0;
                e2 += x * x * winL[(size_t) i];
            }
            const float frameRms = (float) std::sqrt (e2 / sumW);
            fftL.forward (re.data(), im.data());
            const int half = n / 2;
            double maxDb = -300.0;
            for (int k = 0; k <= half; ++k)
            {
                pw[(size_t) k] = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k];
                db[(size_t) k] = 10.0 * std::log10 (pw[(size_t) k] + 1.0e-30);
                maxDb = std::max (maxDb, db[(size_t) k]);
            }
            // peak amplitude of a sine A is A * sumW / 2: its level in dB is 20 log10 (A sumW / 2)
            const double ampRef = 2.0 / sumW;
            const double floorDb = std::max (maxDb - 80.0, 20.0 * std::log10 (1.0e-5 / ampRef));
            peaks.clear();
            const double df = sr / n, fMax = std::min (kBandHi * 1.2, 0.46 * sr);
            for (int k = 2; k < half - 1; ++k)
            {
                const double y = db[(size_t) k];
                if (y > floorDb && y > db[(size_t) k - 1] && y >= db[(size_t) k + 1])
                {
                    const double ym = db[(size_t) k - 1], yp = db[(size_t) k + 1];
                    const double den = ym - 2.0 * y + yp;
                    const double d = den < 0.0 ? std::clamp (0.5 * (ym - yp) / den, -0.5, 0.5) : 0.0;
                    const double pk = y - 0.25 * (ym - yp) * d;
                    const double f = (k + d) * df;
                    if (f < 20.0 || f > fMax) continue;
                    peaks.push_back ({ (float) f, (float) (std::pow (10.0, pk / 20.0) * ampRef) });
                }
            }
            if ((int) peaks.size() > kP)
            {
                std::nth_element (peaks.begin(), peaks.begin() + kP, peaks.end(), [] (const Peak& a, const Peak& b) { return a.a > b.a; });
                peaks.resize ((size_t) kP);
            }
            std::sort (peaks.begin(), peaks.end(), [] (const Peak& a, const Peak& b) { return a.a > b.a; });

            // ---- track: each peak continues the nearest live partial of the last frame, or is born in a free slot
            float* F = &s.tf[(size_t) fr * kP]; float* A = &s.ta[(size_t) fr * kP];
            std::array<bool, kP> taken {}; taken.fill (false);
            for (int i = 0; i < kP; ++i) { F[i] = prevF[(size_t) i]; A[i] = 0.0f; }
            std::array<int, kP> unmatched {}; int nUn = 0;
            for (const auto& p : peaks)
            {
                const double tol = std::max (1.6 * df, 0.035 * p.f);
                int best = -1; double bd = tol;
                for (int i = 0; i < kP; ++i)
                    if (! taken[(size_t) i] && prevA[(size_t) i] > 0.0f)
                    {
                        const double d = std::abs ((double) prevF[(size_t) i] - p.f);
                        if (d < bd) { bd = d; best = i; }
                    }
                if (best >= 0) { taken[(size_t) best] = true; F[best] = p.f; A[best] = p.a; }
                else if (nUn < kP) unmatched[(size_t) nUn++] = (int) (&p - peaks.data());
            }
            for (int u = 0; u < nUn; ++u)
            {
                int slot = -1, dead = 0;
                for (int i = 0; i < kP; ++i)
                    if (! taken[(size_t) i] && prevA[(size_t) i] <= 0.0f && deadFor[(size_t) i] >= dead) { dead = deadFor[(size_t) i]; slot = i; }
                if (slot < 0) break;
                const auto& p = peaks[(size_t) unmatched[(size_t) u]];
                taken[(size_t) slot] = true; F[slot] = p.f; A[slot] = p.a;
            }
            for (int i = 0; i < kP; ++i)
            {
                prevF[(size_t) i] = F[i]; prevA[(size_t) i] = A[i];
                deadFor[(size_t) i] = A[i] > 0.0f ? 0 : std::min (100000, deadFor[(size_t) i] + 1);
            }

            // ---- bands from the long window, the noise left when the partials' lobes are taken out
            for (const auto& p : peaks)
            {
                const int k = (int) std::lround (p.f / df);
                for (int j = std::max (0, k - 4); j <= std::min (half, k + 4); ++j) db[(size_t) j] = -999.0;   // marks the bin as a partial's
            }
            const double normL = 2.0 / ((double) n * sumW2);
            std::array<double, kB> pL {}, rL {};
            for (int b = 0; b < kB; ++b)
            {
                double p = 0.0, r = 0.0;
                for (const auto& w : wL[(size_t) b]) { p += pw[(size_t) w.k] * w.w; if (db[(size_t) w.k] > -998.0) r += pw[(size_t) w.k] * w.w; }
                pL[(size_t) b] = p * normL; rL[(size_t) b] = r * normL;
            }
            // ---- short window (sharp in time) for the bands above 700 Hz
            for (int i = 0; i < ns; ++i)
            {
                const int j = c - ns / 2 + i;
                const double x = (j >= 0 && j < len) ? (double) src[j] : 0.0;
                rs[(size_t) i] = x * winS[(size_t) i]; is[(size_t) i] = 0.0;
            }
            fftS.forward (rs.data(), is.data());
            const double normS = 2.0 / ((double) ns * sumWs2);
            float* BD = &s.band[(size_t) fr * kB]; float* RD = &s.resid[(size_t) fr * kB];
            for (int b = 0; b < kB; ++b)
            {
                double total = pL[(size_t) b], noise = rL[(size_t) b];
                if (bandCentre (b) > 700.0)
                {
                    double p = 0.0;
                    for (const auto& w : wS[(size_t) b]) p += (rs[(size_t) w.k] * rs[(size_t) w.k] + is[(size_t) w.k] * is[(size_t) w.k]) * w.w;
                    p *= normS;
                    const double frac = pL[(size_t) b] > 1.0e-20 ? std::clamp (rL[(size_t) b] / pL[(size_t) b], 0.0, 1.0) : 1.0;
                    // a burst the long window has not seen yet (a consonant, an attack) is noise
                    const double extra = std::max (0.0, p - pL[(size_t) b]);
                    noise = (p - extra) * frac + extra;
                    total = p;
                }
                BD[b] = (float) std::sqrt (std::max (0.0, total));
                s.ld[(size_t) fr * kB + (size_t) b] = (float) (0.5 * std::log (std::max (0.0, total) / bandWidth[(size_t) b] + 1.0e-24));
                RD[b] = (float) std::sqrt (std::max (0.0, std::min (total, noise)));
            }

            // ---- pitch: a harmonic sieve over the strongest partials
            double best = 0.0, bestScore = 0.0, totalA = 0.0;
            for (const auto& p : peaks) if (p.f < 5000.0f) totalA += p.a;
            const int cand = std::min (6, (int) peaks.size());
            for (int ci = 0; ci < cand; ++ci)
                for (int div = 1; div <= 8; ++div)
                {
                    const double f = peaks[(size_t) ci].f / div;
                    if (f < 50.0 || f > 1100.0) continue;
                    double sc = 0.0;
                    for (const auto& p : peaks)
                    {
                        if (p.f >= 5000.0f) continue;
                        const double h = p.f / f; const int hr = (int) std::lround (h);
                        if (hr < 1 || hr > 30) continue;
                        const double dev = std::abs (h - hr);
                        if (dev < 0.08) sc += p.a * (1.0 - dev / 0.08);
                    }
                    sc *= 1.0 + 0.06 * std::log2 (f / 50.0);   // a little in favour of the higher of two that fit (octave errors)
                    if (sc > bestScore) { bestScore = sc; best = f; }
                }
            const double cf = totalA > 0.0 ? std::min (1.0, bestScore / (totalA * (1.0 + 0.06 * std::log2 (std::max (50.0, best) / 50.0)))) : 0.0;
            const bool voiced = cf > 0.55 && frameRms > 1.0e-4f;
            s.f0[(size_t) fr] = voiced ? (float) best : 0.0f;
            s.conf[(size_t) fr] = (float) cf;
            s.rms[(size_t) fr] = frameRms;
            s.maxRms = std::max (s.maxRms, frameRms);
            if (voiced && f0Hist.size() < f0Hist.capacity()) { f0Hist.push_back ((float) best); ++voicedCount; }

            // ---- the picture
            accumulatePicture (s, fr, maxDb);
        }

        void accumulatePicture (Sound& s, int fr, double)
        {
            const int col = std::min (kPicCols - 1, (int) ((long long) fr * kPicCols / std::max (1, s.frames)));
            const double df = sr / n;
            // rows: the loudest bin in each, from the long window's power
            for (int r = 0; r < kPicRows; ++r)
            {
                const double lo = kBandLo * std::pow (kBandHi / kBandLo, (double) r / kPicRows), hi = kBandLo * std::pow (kBandHi / kBandLo, (double) (r + 1) / kPicRows);
                int k0 = (int) std::floor (lo / df), k1 = (int) std::ceil (hi / df);
                k0 = std::clamp (k0, 1, n / 2 - 1); k1 = std::clamp (k1, k0, n / 2 - 1);
                double m = 0.0; for (int k = k0; k <= k1; ++k) m = std::max (m, pw[(size_t) k]);
                const float lvl = (float) (10.0 * std::log10 (m + 1.0e-30) + 20.0 * std::log10 (2.0 / sumW));   // dBFS of a sine
                colAcc[(size_t) r] = std::max (colAcc[(size_t) r], lvl + 95.0f);
            }
            // partials of the first frame in the column
            if (colCount == 0)
            {
                const float* F = &s.tf[(size_t) fr * kP]; const float* A = &s.ta[(size_t) fr * kP];
                std::array<int, kP> idx {}; for (int i = 0; i < kP; ++i) idx[(size_t) i] = i;
                std::partial_sort (idx.begin(), idx.begin() + kPicTrk, idx.end(), [&] (int a, int b) { return A[a] > A[b]; });
                for (int k = 0; k < kPicTrk; ++k) { colTrkF[(size_t) k] = F[idx[(size_t) k]]; colTrkA[(size_t) k] = A[idx[(size_t) k]]; }
            }
            colLoud = std::max (colLoud, s.rms[(size_t) fr]);
            if (s.f0[(size_t) fr] > 0.0f) colPitch = s.f0[(size_t) fr];
            ++colCount;
            const int nextCol = std::min (kPicCols - 1, (int) ((long long) (fr + 1) * kPicCols / std::max (1, s.frames)));
            if (nextCol != col || fr + 1 >= s.frames)
            {
                // finish this column (and any the sound is too short to reach, by repeating it)
                const int last = fr + 1 >= s.frames ? kPicCols - 1 : nextCol - 1;
                for (int cc = col; cc <= last; ++cc)
                {
                    for (int r = 0; r < kPicRows; ++r) s.picSpec[(size_t) (cc * kPicRows + r)] = (std::uint8_t) std::clamp ((int) (colAcc[(size_t) r] * 2.68f), 0, 255);
                    for (int k = 0; k < kPicTrk; ++k)
                    {
                        const double rp = colTrkA[(size_t) k] > 0.0f ? picRowPos (colTrkF[(size_t) k]) : 0.0;
                        const double ld = colTrkA[(size_t) k] > 0.0f ? 20.0 * std::log10 (colTrkA[(size_t) k] + 1.0e-9) + 80.0 : 0.0;
                        s.picTrk[(size_t) ((cc * kPicTrk + k) * 2)]     = (std::uint8_t) std::clamp ((int) (rp * 255.0 / kPicRows), 0, 255);
                        s.picTrk[(size_t) ((cc * kPicTrk + k) * 2 + 1)] = (std::uint8_t) std::clamp ((int) (ld * 3.2), 0, 255);
                    }
                    s.picLoud[(size_t) cc] = (std::uint8_t) std::clamp ((int) ((20.0 * std::log10 (colLoud + 1.0e-9) + 60.0) * 4.25), 0, 255);
                    s.picPitch[(size_t) cc] = colPitch > 0.0f ? (std::uint8_t) std::clamp ((int) (std::log2 (colPitch / 50.0) / std::log2 (1100.0 / 50.0) * 254.0) + 1, 1, 255) : 0;
                }
                s.picCols = last + 1;
                ++s.version;
                colAcc.fill (0.0f); colLoud = 0.0f; colPitch = 0.0f; colCount = 0;
            }
        }

        void finishTracks (Sound& s)
        {
            // the root: the median pitch of the voiced frames
            if (voicedCount > 0)
            {
                auto mid = f0Hist.begin() + (long) (f0Hist.size() / 2);
                std::nth_element (f0Hist.begin(), mid, f0Hist.end());
                s.rootHz = (double) *mid;
            }
            else s.rootHz = 0.0;
            f0Hist.clear();
            s.tracksReady = true;
            ++s.version;
        }

        // one band-limited single-cycle table: page p (a moment of the sound), copy m (kHarm >> m harmonics)
        void buildTable (Sound& s, int p, int m)
        {
            const int fr = std::clamp ((int) std::lround ((double) p * (s.frames - 1) / (kPages - 1)), 0, std::max (0, s.frames - 1));
            const double g = s.f0[(size_t) fr] > 0.0f ? (double) s.f0[(size_t) fr] : (s.rootHz > 0.0 ? s.rootHz : 130.8128);
            if (m == 0)
            {
                // the harmonic amplitudes of this moment: the partials near each harmonic, with its noise as a floor
                const float* F = &s.tf[(size_t) fr * kP]; const float* A = &s.ta[(size_t) fr * kP];
                for (int h = 1; h <= kHarm; ++h)
                {
                    const double fh = h * g;
                    if (fh > 0.45 * sr) { harm[(size_t) h] = 0.0; continue; }
                    double a2 = 0.0;
                    for (int i = 0; i < kP; ++i) if (A[i] > 0.0f && std::abs (F[i] - fh) < 0.5 * g) a2 += (double) A[i] * A[i];
                    const double bp = std::clamp (bandPos (fh), 0.0, (double) (kB - 1));
                    const int b0 = std::min (kB - 2, (int) bp); const double t = bp - b0;
                    const double w0 = bandEdge (b0 + 1) - bandEdge (b0), w1 = bandEdge (b0 + 2) - bandEdge (b0 + 1);
                    const float* R = &s.resid[(size_t) fr * kB];
                    const double psd = (1.0 - t) * R[b0] * R[b0] / w0 + t * R[b0 + 1] * R[b0 + 1] / w1;
                    harm[(size_t) h] = std::sqrt (a2 + 2.0 * psd * g);
                }
            }
            const int hmax = kHarm >> m;
            for (int i = 0; i < kTL; ++i) { tr[(size_t) i] = 0.0; ti[(size_t) i] = 0.0; }
            for (int h = 1; h <= hmax && h < kTL / 2; ++h)
            {
                // x[i] = sum H cos (2 pi h i / TL + phi): the forward transform of conj, conjugated back
                tr[(size_t) h] = 0.5 * harm[(size_t) h] * std::cos (phase[(size_t) h]);
                ti[(size_t) h] = -0.5 * harm[(size_t) h] * std::sin (phase[(size_t) h]);
                tr[(size_t) (kTL - h)] = tr[(size_t) h];
                ti[(size_t) (kTL - h)] = -ti[(size_t) h];
            }
            fftT.forward (tr.data(), ti.data());
            float* T = &s.table[(size_t) (p * kMips + m) * kTL];
            if (m == 0)
            {
                double e = 0.0, pk = 0.0;
                for (int i = 0; i < kTL; ++i) { e += tr[(size_t) i] * tr[(size_t) i]; pk = std::max (pk, std::abs (tr[(size_t) i])); }
                const double tRms = std::sqrt (e / kTL);
                tableScale = pk > 1.0e-12 ? 1.0 / pk : 0.0;
                s.pageGain[(size_t) p] = (float) (tRms > 1.0e-12 ? (double) s.rms[(size_t) fr] / (tRms * tableScale) : 0.0);
            }
            for (int i = 0; i < kTL; ++i) T[i] = (float) (tr[(size_t) i] * tableScale);
        }

        double sr = 48000.0; int n = 2048, ns = 512, hop = 256, len = 0;
        const float* src = nullptr;
        Fft fftL, fftS, fftT;
        std::vector<double> winL, winS, re, im, pw, db, rs, is, tr, ti;
        double sumW = 1.0, sumW2 = 1.0, sumWs2 = 1.0, tableScale = 1.0;
        std::array<std::vector<BinW>, kB> wL, wS;
        std::array<double, kB> bandWidth {};
        std::vector<Peak> peaks;
        std::array<float, kP> prevF {}, prevA {}; std::array<int, kP> deadFor {};
        std::array<double, kHarm + 1> phase {}, harm {};
        std::vector<float> f0Hist; int voicedCount = 0;
        std::array<float, kPicRows> colAcc {}; std::array<float, kPicTrk> colTrkF {}, colTrkA {};
        float colLoud = 0.0f, colPitch = 0.0f; int colCount = 0;
    };
}
