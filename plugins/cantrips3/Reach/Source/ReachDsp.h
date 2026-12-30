#pragma once

// Reach DSP (plain C++): a voice reaches for a machine.
//
// The machine hears the voice as a picture: a spectrogram cut into pixels. Every analysis frame (a 512-sample Hann window, one
// frame every sample-rate / Machine Pitch samples) its magnitudes are
//   - gathered into Bands (log-spaced from 80 Hz to 12 kHz, the power mean of the bins in each band),
//   - held for Frame Hold frames (the picture only changes once in a while),
//   - quantised to Colours levels over 70 dB (so each pixel is one of a few flat levels),
// and the machine speaks the picture with zero phase: every frame is a pulse at the frame's centre with that spectrum, so the voice
// comes out on one buzz, Machine Pitch, whatever its own pitch was (a classic robot voice, but of pixels). Grit lowers its own
// sample rate and bit depth. Reach is the gap between the plain voice and the machine (an equal-power blend of the voice, delayed to
// line up, and the machine); where the gap is smallest, around 50, a Spark jumps: short noise-and-tone crackles with a random place,
// more of them the louder the voice. Latency is one frame (512 samples).
//
// That machine is Pixel. The other one is The Core (2.0): Liturgy's own engine (LiturgyDsp.h) on its opening preset, Ancient Core, with
// Reach as its Awakening, Machine Pitch as its note, Grit as its Crush, and Intone, Depth and Chamber as they are there. The rest of the
// preset is fixed. The Spark is added on top. Its latency is Liturgy's (33.5 ms); Pixel keeps its one frame. So a change to Liturgy's
// sound changes Reach too, and bumps it.
//
// ARM INPUT records the next thing you play on the track into the one slot; AUDITION plays it through the machine in place of the
// track. The same sound is exported at several Reach settings and as a sweep from the voice to the machine over its length
// (renderTake). No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "LiturgyDsp.h"
#include "ReachParams.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace rch
{
    constexpr int N = 512, NB = N / 2 + 1, kMask = 4095, kCols = 32, kRows = 16;

    inline double softLimit (double x)
    {
        const double a = std::abs (x);
        if (a < 0.9) return x;
        return (x < 0 ? -1.0 : 1.0) * (0.9 + 0.1 * std::tanh ((a - 0.9) / 0.1));
    }

    // a small radix-2 FFT of N points
    struct Fft
    {
        std::array<double, N / 2> cs {}, sn {};
        std::array<int, N> rev {};
        Fft()
        {
            for (int i = 0; i < N / 2; ++i) { cs[(size_t) i] = std::cos (-6.283185307179586 * i / N); sn[(size_t) i] = std::sin (-6.283185307179586 * i / N); }
            int bits = 0; while ((1 << bits) < N) ++bits;
            for (int i = 0; i < N; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
        }
        void run (double* re, double* im, bool inverse) const
        {
            for (int i = 0; i < N; ++i) { const int j = rev[(size_t) i]; if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); } }
            for (int len = 2; len <= N; len <<= 1)
            {
                const int half = len / 2, step = N / len;
                for (int i = 0; i < N; i += len)
                    for (int k = 0; k < half; ++k)
                    {
                        const double wr = cs[(size_t) (k * step)], wi = inverse ? -sn[(size_t) (k * step)] : sn[(size_t) (k * step)];
                        const double xr = re[i + k + half] * wr - im[i + k + half] * wi, xi = re[i + k + half] * wi + im[i + k + half] * wr;
                        re[i + k + half] = re[i + k] - xr; im[i + k + half] = im[i + k] - xi;
                        re[i + k] += xr; im[i + k] += xi;
                    }
            }
        }
    };

    struct Settings
    {
        double reach = 0.5, pitch = 130.0, grit = 0.15, spark = 0.5, machG = 1.0, outG = 1.0;
        int bands = 20, hold = 3, colours = 10;

        static Settings from (const float* p)
        {
            Settings s;
            s.reach = std::max (0.0f, std::min (1.0f, p[pReach] * 0.01f)); s.pitch = p[pPitch]; s.grit = p[pGrit] * 0.01; s.spark = p[pSpark] * 0.01;
            s.machG = sk::dbToLin (p[pMachineLvl]); s.outG = sk::dbToLin (p[pOutput]);
            s.bands = (int) std::lround (p[pBands]); s.hold = std::max (1, (int) std::lround (p[pHold])); s.colours = std::max (2, (int) std::lround (p[pColours]));
            return s;
        }
    };

    //==========================================================================
    class Engine
    {
    public:
        struct Pixels { std::array<uint8_t, kCols * kRows> v {}; int head = 0; int count = 0; };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (int i = 0; i < N; ++i) hann[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * i / N);
            rng.seed (4242u);
            rebuildBands();
            reset();
        }

        void reset()
        {
            for (auto& c : ch) c = Chan();
            n = 0; nextC = (double) (N / 2);
            sparkEnv = 0.0; flash = 0.0; ra = 1.0; rb = 0.0;
            for (auto& s : sparks) s.on = false;
            pix = Pixels();
        }

        void seed (unsigned s) { rng.seed (s * 2654435761u + 4242u); }
        void set (const Settings& s)
        {
            const bool rebuild = s.bands != st.bands;
            st = s;
            if (rebuild) rebuildBands();
        }
        int latency() const { return N; }
        const Pixels& pixels() const { return pix; }
        double sparkL = 0.0, sparkR = 0.0;   // the spark alone, for The Core
        double sparkFlash() const { return flash; }
        double reachNow() const { return rbTarget; }

        // one stereo sample in, one out (the voice delayed by one frame, the machine, the spark)
        inline void process (double inL, double inR, double& outL, double& outR)
        {
            const double in[2] = { inL, inR };
            // the gap: smoothed
            const double tgt = st.reach;
            rbTarget = tgt;
            double ta = std::cos (tgt * 1.5707963267948966), tb = std::sin (tgt * 1.5707963267948966);
            if (ta < 1.0e-9) ta = 0.0;
            if (tb < 1.0e-9) tb = 0.0;
            ra += (ta - ra) * 0.004; rb += (tb - rb) * 0.004;
            if (std::abs (ta - ra) < 1.0e-12) ra = ta;
            if (std::abs (tb - rb) < 1.0e-12) rb = tb;
            double y[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[(size_t) c];
                s.in[(size_t) (n & kMask)] = in[c];
                s.dry[(size_t) (n & kMask)] = in[c];
            }
            ++n;
            // frames: every one that is ready (its window's last sample has arrived)
            const bool machineOn = st.reach > 1.0e-4 || rb > 1.0e-4;
            while ((int64_t) std::llround (nextC) + N / 2 <= n)
            {
                const int64_t cen = (int64_t) std::llround (nextC);
                if (machineOn) for (int c = 0; c < 2; ++c) frame (ch[(size_t) c], cen, c == 0);
                nextC += sr / std::max (20.0, st.pitch);
            }
            double dryMono = 0.0;
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[(size_t) c];
                const int64_t T = n - 1 - N;
                const double dry = T >= 0 ? s.dry[(size_t) (T & kMask)] : 0.0;
                double mach = T >= 0 ? s.out[(size_t) (T & kMask)] : 0.0;
                if (T >= 0) s.out[(size_t) (T & kMask)] = 0.0;
                // grit: a lower sample rate and fewer bits
                if (st.grit > 0.001)
                {
                    if (--s.holdN <= 0) { const double lv = std::pow (2.0, 15.0 - 9.0 * st.grit); s.gHeld = std::round (mach * lv) / lv; s.holdN = 1 + (int) (5.0 * st.grit * st.grit); }
                    mach = s.gHeld;
                }
                y[c] = dry * ra + mach * rb * st.machG;
                dryMono += 0.5 * dry;
            }
            // the spark: where the gap is smallest, while the voice is speaking
            sparkEnv += (std::abs (dryMono) - sparkEnv) * (std::abs (dryMono) > sparkEnv ? 0.02 : 0.0004);
            const double zone = 4.0 * st.reach * (1.0 - st.reach);
            if (st.spark > 0.0 && zone > 0.01)
            {
                const double rate = st.spark * 55.0 * zone * std::min (1.0, sparkEnv * 8.0);
                if (rng.uni() < rate / sr) startSpark();
            }
            double sl = 0.0, sr_ = 0.0;
            for (auto& s : sparks)
            {
                if (! s.on) continue;
                const double e = std::exp (-(double) s.age / s.tau);
                s.ph += s.hz / sr; if (s.ph > 1.0) s.ph -= 1.0;
                const double v = (0.55 * rng.bip() + 0.45 * std::sin (6.283185307179586 * s.ph)) * e * s.amp;
                sl += v * s.pl; sr_ += v * s.pr;
                if (++s.age > (int) (s.tau * 7.0)) s.on = false;
            }
            flash = std::max (flash * 0.9995, std::min (1.0, std::abs (sl) + std::abs (sr_)));
            sparkL = sl * st.spark * 0.5; sparkR = sr_ * st.spark * 0.5;
            outL = y[0] + sparkL; outR = y[1] + sparkR;
        }

    private:
        struct Chan
        {
            std::array<double, kMask + 1> in {}, dry {}, out {};
            std::array<double, 64> held {};
            int holdCnt = 1000, holdN = 0;
            double heldRows[kRows] {};
            double gHeld = 0.0;
        };
        struct Spark { bool on = false; int age = 0; double tau = 1.0, hz = 3000.0, ph = 0.0, amp = 0.3, pl = 0.7, pr = 0.7; };

        void startSpark()
        {
            for (auto& s : sparks)
                if (! s.on)
                {
                    s.on = true; s.age = 0; s.tau = (0.0003 + 0.0016 * rng.uni()) * sr; s.hz = 2500.0 + 4500.0 * rng.uni(); s.ph = 0.0;
                    s.amp = (0.25 + 0.75 * rng.uni()) * std::min (1.0, sparkEnv * 10.0);   // (a quiet voice sparks quietly)
                    const double a = (rng.uni() * 2.0 - 1.0 + 1.0) * 0.7853981633974483;
                    s.pl = std::cos (a); s.pr = std::sin (a);
                    return;
                }
        }

        // the bands: log-spaced edges between 80 Hz and 12 kHz, each at least one bin wide
        void rebuildBands()
        {
            const double fLo = 80.0, fHi = std::min (12000.0, 0.45 * sr), binHz = sr / N;
            const int want = std::max (2, std::min (64, st.bands));
            nb = 0;
            int prev = std::max (1, (int) std::lround (fLo / binHz));
            bandStart[0] = prev;
            for (int b = 1; b <= want; ++b)
            {
                int e = (int) std::lround (fLo * std::pow (fHi / fLo, (double) b / want) / binHz);
                e = std::max (e, prev + 1);
                if (e > NB - 1) { e = NB - 1; }
                if (e <= prev) break;
                bandStart[(size_t) ++nb] = e; prev = e;
                if (e >= NB - 1) break;
            }
            // the rows of the picture in the window: 16 log-spaced rows
            int rp = bandStart[0];
            rowStart[0] = rp;
            for (int r = 1; r <= kRows; ++r)
            {
                int e = (int) std::lround (fLo * std::pow (fHi / fLo, (double) r / kRows) / binHz);
                e = std::max (e, rp + 1); e = std::min (e, NB - 1);
                rowStart[(size_t) r] = e; rp = e;
            }
        }

        void frame (Chan& s, int64_t cen, bool display)
        {
            double re[N], im[N];
            const int64_t base = cen - N / 2;
            for (int i = 0; i < N; ++i) { re[i] = s.in[(size_t) ((base + i) & kMask)] * hann[(size_t) i]; im[i] = 0.0; }
            fft.run (re, im, false);
            if (++s.holdCnt >= st.hold)
            {   // a new picture: band magnitudes, quantised
                s.holdCnt = 0;
                const double step = 70.0 / (double) st.colours;
                for (int b = 0; b < nb; ++b)
                {
                    double pw = 0.0;
                    const int a = bandStart[(size_t) b], e = bandStart[(size_t) b + 1];
                    for (int k = a; k < e; ++k) pw += re[k] * re[k] + im[k] * im[k];
                    const double mag = std::sqrt (pw / (double) std::max (1, e - a));
                    const double db = 20.0 * std::log10 (mag / 128.0 + 1.0e-9);        // 0 dB: a full-scale sine
                    if (db < -70.0) { s.held[(size_t) b] = 0.0; continue; }
                    const double q = std::floor (db / step + 0.5) * step;
                    s.held[(size_t) b] = 128.0 * std::pow (10.0, q / 20.0);
                }
                if (display) pushColumn (s);
            }
            // the machine speaks the picture with zero phase: a pulse at the frame's centre
            for (int i = 0; i < N; ++i) { re[i] = 0.0; im[i] = 0.0; }
            for (int b = 0; b < nb; ++b)
            {
                const double m = s.held[(size_t) b];
                for (int k = bandStart[(size_t) b]; k < bandStart[(size_t) b + 1]; ++k) { re[k] = m; if (k > 0 && k < N / 2) re[N - k] = m; }
            }
            fft.run (re, im, true);
            const double gain = std::sqrt ((sr / std::max (20.0, st.pitch)) / (0.375 * N)) / (double) N;
            for (int j = 0; j < N; ++j)
                s.out[(size_t) ((base + j) & kMask)] += re[(j + N / 2) % N] * hann[(size_t) j] * gain;
        }

        void pushColumn (Chan& s)
        {
            pix.head = (pix.head + 1) % kCols; pix.count = std::min (kCols, pix.count + 1);
            const double step = 70.0 / (double) st.colours;
            for (int r = 0; r < kRows; ++r)
            {
                // the loudest quantised band in this row's range
                double best = -90.0;
                for (int b = 0; b < nb; ++b)
                {
                    const int a = bandStart[(size_t) b], e = bandStart[(size_t) b + 1];
                    if (e <= rowStart[(size_t) r] || a >= rowStart[(size_t) r + 1]) continue;
                    best = std::max (best, s.held[(size_t) b] > 0.0 ? 20.0 * std::log10 (s.held[(size_t) b] / 128.0) : -90.0);
                }
                (void) step;
                const double lv = std::max (0.0, std::min (1.0, (best + 70.0) / 70.0));
                pix.v[(size_t) (pix.head * kRows + r)] = (uint8_t) std::lround (lv * 255.0);
            }
        }

        double sr = 48000.0, nextC = N / 2, sparkEnv = 0.0, flash = 0.0, ra = 1.0, rb = 0.0, rbTarget = 0.0;
        int64_t n = 0;
        int nb = 0;
        std::array<int, 66> bandStart {}, rowStart {};
        std::array<double, N> hann {};
        std::array<Chan, 2> ch {};
        std::array<Spark, 4> sparks {};
        Settings st;
        Fft fft;
        sk::Rng rng;
        Pixels pix;
    };

    // The note The Core stands on: the nearest one to Machine Pitch (MIDI number)
    inline int coreNote (float hz) { return (int) std::lround (69.0 + 12.0 * std::log2 (std::max (20.0, (double) hz) / 440.0)); }

    // Liturgy's Ancient Core with Reach's dials on it
    using CoreValues = std::array<float, ltg::kNumParams>;
    inline const CoreValues& corePreset()
    {
        static const CoreValues v = []
        {
            CoreValues q {};
            for (int i = 0; i < ltg::kNumParams; ++i) q[(size_t) i] = ltg::kParams[i].def;
            for (const auto& p : ltg::presets())
                if (std::strcmp (p.name, "Ancient Core") == 0) { for (const auto& x : p.values) q[(size_t) x.first] = x.second; break; }
            return q;
        }();
        return v;
    }
    inline void coreSettings (const float* p, CoreValues& q)
    {
        q = corePreset();
        const int midi = coreNote (p[pPitch]);
        q[ltg::pRoot] = (float) (midi % 12);
        q[ltg::pOctave] = (float) std::max (1, std::min (4, midi / 12 - 1));
        q[ltg::pAwakening] = std::max (0.0f, std::min (100.0f, p[pReach]));
        q[ltg::pIntone] = p[pIntone]; q[ltg::pDepth] = p[pDepth]; q[ltg::pChamber] = p[pChamber]; q[ltg::pCrush] = p[pGrit];
    }

    // The Core's latency before any engine exists (the host asks as a session loads): Liturgy's limiter (1.5 ms) and its 32 ms of look-ahead
    inline int latencyOf (const float* p, double sr)
    {
        if (std::lround (p[pMachine]) != mCore) return N;
        return std::max (1, (int) std::round (1.5 * 0.001 * sr)) + (int) std::ceil (0.032 * sr);
    }

    // Both machines and the change from one to the other. Pixel's engine always runs (it draws the picture and makes the spark); The Core
    // only while it is chosen or fading out.
    class Machines
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            (void) corePreset();                       // (built here, not on the audio thread)
            pixel.prepare (sr);
            core.prepare (sr); core.setOutput (sk::OutMode::stereo, 0.0);
            coreLat = core.getLatencySamples();
            for (auto& d : late) d.init (coreLat + 8);
            fadeStep = 1.0 / (0.01 * sr);
            reset();
        }
        void reset()
        {
            pixel.reset(); core.reset();
            for (auto& d : late) d.clear();
            now = want; fade = 1.0; fresh = true;
        }
        void seed (unsigned s) { pixel.seed (s); core.regenerate (s); }
        void set (const float* p, const Settings& s)
        {
            pixel.set (s);
            want = std::lround (p[pMachine]) == mCore ? mCore : mPixel;
            if (want == mCore || now == mCore) { coreSettings (p, values); core.setParams (values.data()); }
            if (fresh) now = want;                     // nothing has sounded yet: no fade
        }
        int latency() const { return want == mCore ? coreLat : N; }
        int maxLatency() const { return std::max (N, coreLat); }
        const Engine& picture() const { return pixel; }

        inline void process (double inL, double inR, double& l, double& r)
        {
            fresh = false;
            pixel.process (inL, inR, l, r);
            late[0].push (pixel.sparkL); late[1].push (pixel.sparkR);
            if (now == mCore)
            {
                double o[8] = {};
                core.process (inL, inR, o);
                l = o[0] + late[0].readInt (coreLat - N); r = o[1] + late[1].readInt (coreLat - N);
            }
            if (now != want)
            {   // 10 ms out, the change at silence, 10 ms in
                fade -= fadeStep;
                if (fade <= 0.0) { fade = 0.0; now = want; if (now == mCore) core.reset(); }
            }
            else if (fade < 1.0) fade = std::min (1.0, fade + fadeStep);
            if (fade < 1.0) { l *= fade; r *= fade; }
        }

    private:
        Engine pixel;
        ltg::Dsp core;
        CoreValues values {};
        std::array<sk::Ring, 2> late;
        double sr = 48000.0, fade = 1.0, fadeStep = 0.002;
        int coreLat = 1608, now = mPixel, want = mPixel;
        bool fresh = true;
    };

    // A whole take, now (the editor's render thread): the sound through the machine at one Reach, or swept from the voice to the machine
    // over its length (mode 1). Fills L and R; false if cancelled or too short.
    inline bool renderTake (const float* x, int n, double sr, const float* prm, unsigned seed, bool sweep, std::vector<float>& L, std::vector<float>& R,
                            const std::atomic<bool>* cancel = nullptr)
    {
        if (x == nullptr || n < 256) return false;
        auto e = std::make_unique<Machines>();
        std::vector<float> p (prm, prm + kNumParams);
        const bool core = std::lround (p[pMachine]) == mCore;
        if (sweep) p[pReach] = 0.0f;
        Settings s = Settings::from (p.data());
        e->prepare (sr); e->seed (seed);
        e->set (p.data(), s);
        const int lat = e->latency(), tail = (int) ((core ? 1.5 : 0.35) * sr), total = n + lat + tail;   // (The Core rings on in its chamber)
        L.assign ((size_t) (n + tail), 0.0f); R.assign ((size_t) (n + tail), 0.0f);
        for (int i = 0; i < total; ++i)
        {
            if (sweep && (i & 255) == 0) { p[pReach] = 100.0f * std::min (1.0f, (float) ((double) i / (double) std::max (1, n))); s = Settings::from (p.data()); e->set (p.data(), s); }
            const double v = i < n ? (double) x[i] : 0.0;
            double l, r; e->process (v, v, l, r);
            if (i >= lat) { L[(size_t) (i - lat)] = (float) softLimit (l * s.outG); R[(size_t) (i - lat)] = (float) softLimit (r * s.outG); }
            if ((i & 0xffff) == 0 && cancel != nullptr && cancel->load()) return false;
        }
        return true;
    }

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 30.0;

        struct View
        {
            std::array<uint8_t, kCols * kRows> pix {};
            int pixHead = 0, pixCount = 0;
            float level = 0.0f, reach = 0.5f, spark = 0.0f, inLevel = 0.0f;
            int memVersion = 0, captures = 0;
            bool hasSound = false, armed = false, recording = false, playing = false;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            capture.prepare (sr, kMaxSeconds); capture.setTidy (true);
            eng.prepare (sr);
            prm.fill (0.0f);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            derive();
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            reset();
        }

        void reset() { eng.reset(); capture.reset(); playing = false; audPos = 0; lvl = inLvl = 0.0; }

        void regenerate (unsigned int s) { seed = s ? s : 1u; eng.seed (seed); }
        void setOutput (sk::OutMode, double) {}
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return eng.latency(); }
        int maxLatencySamples() const { return eng.maxLatency(); }

        void command (int c)
        {
            if (c == cmdArm) { playing = false; capture.toggle(); }
            else if (c == cmdPlay)
            {
                if (playing) { playing = false; return; }
                if (mMeta.size() < 3 || mMeta[0] < 512.0f || capture.recording) return;
                audPos = 0; playing = true;
            }
        }

        // ---- your sound (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            playing = false;
            ++memVersion;
        }

        void setParams (const float* v)
        {
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            derive();
        }

        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            if (capture.process (0.5 * (inL + inR), captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;
            inLvl = std::max (inLvl * 0.9995, std::abs (inL) + std::abs (inR));
            if (playing)
            {   // the loaded sound stands in for the track
                const int len = std::min ((int) mMeta[0], cap);
                if (audPos < len) { inL = inR = (double) mAudio[(size_t) audPos++]; }
                else { inL = inR = 0.0; if (++audPos > len + eng.latency() + (int) ((eng.latency() > N ? 1.5 : 0.4) * sr)) playing = false; }
            }
            double l, r; eng.process (inL, inR, l, r);
            l *= cfg.outG; r *= cfg.outG;
            l = softLimit (l); r = softLimit (r);
            out[0] = std::isfinite (l) ? l : 0.0; out[1] = std::isfinite (r) ? r : 0.0;
            for (int k = 2; k < 8; ++k) out[k] = 0.0;
            lvl = std::max (lvl * 0.9997, std::abs (l) + std::abs (r));
        }

        void fillView (View& v) const
        {
            const auto& px = eng.picture().pixels();
            v.pix = px.v; v.pixHead = px.head; v.pixCount = px.count;
            v.level = (float) std::min (1.0, lvl * 1.5); v.inLevel = (float) std::min (1.0, inLvl * 1.5); v.reach = (float) cfg.reach; v.spark = (float) eng.picture().sparkFlash();
            v.memVersion = memVersion; v.hasSound = mMeta.size() >= 3 && mMeta[0] >= 512.0f;
            v.armed = capture.armed; v.recording = capture.recording; v.playing = playing; v.captures = capture.captures;
        }

    private:
        void derive() { cfg = Settings::from (prm.data()); eng.set (prm.data(), cfg); }

        double sr = 48000.0, lvl = 0.0, inLvl = 0.0;
        int cap = 0, memVersion = 0, audPos = 0;
        unsigned seed = 1u;
        std::array<float, kNumParams> prm {};
        std::vector<float> mAudio, mMeta;
        Settings cfg;
        Machines eng;
        bool captureAllowed = true, playing = false;
        sk::Capture capture;
    };
}
