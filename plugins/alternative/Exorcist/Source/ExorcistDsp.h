#pragma once

// Exorcist engine: recorded-voice cleanup for game and film voice-over. Plain C++17, no JUCE.
//
// Signal path (every channel the same, detection linked over all channels):
//   input -> CLICKS (look-ahead LAc: HF spike detector on the channel mean, AR interpolation
//            of the few ms under each click, in every channel)
//         -> HUM (narrow notch bank on the tracked 50/60 Hz mains and up to 8 harmonics)
//         -> STFT (N = 1024 at 44.1/48 kHz, hop N/4, sqrt-Hann; D = 2 frames of decision look-ahead):
//            HISS (decision-directed Wiener, learned noise profile, Floor, Keep air),
//            ROOM (late-reverb estimate from the measured decay), BREATH (whole-frame gain),
//            TEETH (de-ess band, de-plosive low band)
//         -> LEVEL (slow evener on voiced frames) -> Output -> look-ahead limiter (LAl) at Ceiling
// Latency (constant, reported): LAc + N + D * N/4 + LAl (1776 samples = 37 ms at 48 kHz).
// Listen outputs input minus output (time-aligned, before the evener and output gain).
// With every amount at 0 the output is the input delayed by the latency, bit for bit.

#include "SkSpatial.h"
#include "SkLayout.h"
#include "ExorcistAnalysis.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

namespace exo
{
    constexpr double kPi = 3.14159265358979323846;
    constexpr int MaxCh = 8;

    inline int nextPow2 (int v) { int p = 1; while (p < v) p <<= 1; return p; }
    inline double dbp (double power) { return 10.0 * std::log10 (power + 1e-15); }

    // radix-2 complex FFT (unscaled inverse)
    struct Fft
    {
        int n = 0;
        std::vector<double> c, s;
        std::vector<int> rev;
        void init (int size)
        {
            n = size;
            c.assign ((size_t) n / 2, 0.0); s.assign ((size_t) n / 2, 0.0);
            for (int k = 0; k < n / 2; ++k) { c[(size_t) k] = std::cos (2.0 * kPi * k / n); s[(size_t) k] = std::sin (2.0 * kPi * k / n); }
            int bits = 0; while ((1 << bits) < n) ++bits;
            rev.assign ((size_t) n, 0);
            for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if ((i >> b) & 1) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
        }
        void run (double* re, double* im, bool inverse) const
        {
            for (int i = 0; i < n; ++i) { const int j = rev[(size_t) i]; if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); } }
            for (int len = 2; len <= n; len <<= 1)
            {
                const int half = len / 2, step = n / len;
                for (int i = 0; i < n; i += len)
                    for (int k = 0; k < half; ++k)
                    {
                        const double wr = c[(size_t) (k * step)], wi = inverse ? s[(size_t) (k * step)] : -s[(size_t) (k * step)];
                        const int a = i + k, b = a + half;
                        const double tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
                        re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
                    }
            }
        }
    };

    // biquad, transposed direct form II
    struct Bq
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        inline double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        void reset() { z1 = z2 = 0; }
        void setLp (double sr, double f, double q = 0.70710678)
        {
            const double w = 2 * kPi * f / sr, cw = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
            b0 = (1 - cw) / 2 / a0; b1 = (1 - cw) / a0; b2 = b0; a1 = -2 * cw / a0; a2 = (1 - al) / a0;
        }
        void setHp (double sr, double f, double q = 0.70710678)
        {
            const double w = 2 * kPi * f / sr, cw = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
            b0 = (1 + cw) / 2 / a0; b1 = -(1 + cw) / a0; b2 = b0; a1 = -2 * cw / a0; a2 = (1 - al) / a0;
        }
        // band-pass with 0 dB at the centre (x - d * bp(x) is a notch of depth 1 - d)
        void setBp (double sr, double f, double bwHz)
        {
            const double w = 2 * kPi * f / sr, cw = std::cos (w), q = f / std::max (0.1, bwHz), al = std::sin (w) / (2 * q), a0 = 1 + al;
            b0 = al / a0; b1 = 0; b2 = -al / a0; a1 = -2 * cw / a0; a2 = (1 - al) / a0;
        }
    };

    // complex demodulator: x * e^(-jwn), four one-pole low-passes (about 3 Hz wide)
    struct Demod
    {
        double pr = 1, pi = 0, rr = 1, ri = 0, s1r = 0, s1i = 0, s3r = 0, s3i = 0, s4r = 0, s4i = 0, s2r = 0, s2i = 0;
        void tune (double f, double fs) { rr = std::cos (2 * kPi * f / fs); ri = -std::sin (2 * kPi * f / fs); }
        inline void push (double x, double c)
        {
            const double nr = pr * rr - pi * ri, ni = pr * ri + pi * rr; pr = nr; pi = ni;
            s1r += c * (x * pr - s1r); s1i += c * (x * pi - s1i);
            s3r += c * (s1r - s3r);    s3i += c * (s1i - s3i);
            s4r += c * (s3r - s4r);    s4i += c * (s3i - s4i);
            s2r += c * (s4r - s2r);    s2i += c * (s4i - s2i);
        }
        void renorm() { const double m = 1.0 / std::sqrt (pr * pr + pi * pi); pr *= m; pi *= m; }
        double pow() const { return s2r * s2r + s2i * s2i; }   // a sine of amplitude A gives A^2 / 4
    };

    // hum meter: 50 and 60 Hz, 8 harmonics, each with two side probes (+-15 Hz), at about 6 kHz
    struct HumMeter
    {
        static constexpr int NH = 8;
        Bq lp1, lp2;
        int dec = 8, cnt = 0, rn = 0;
        double fsd = 6000.0, c = 0.0;
        double base[2] = { 50.0, 60.0 }, off[2] = { 0.0, 0.0 };
        Demod d[2][NH][3];
        void prepare (double sr)
        {
            dec = std::max (1, (int) std::lround (sr / 6000.0));
            fsd = sr / dec;
            lp1.setLp (sr, 1000.0, 0.5412); lp2.setLp (sr, 1000.0, 1.3066);
            c = 1.0 - std::exp (-2 * kPi * 3.0 / fsd);
            reset();
        }
        void reset()
        {
            lp1.reset(); lp2.reset(); cnt = 0; rn = 0;
            for (auto& b : d) for (auto& h : b) for (auto& x : h) x = Demod{};
            off[0] = off[1] = 0.0;
            tune (0); tune (1);
        }
        void tune (int b)
        {
            for (int h = 0; h < NH; ++h)
            {
                const double f = (h + 1) * (base[b] + off[b]);
                d[b][h][0].tune (f, fsd); d[b][h][1].tune (f - 15.0, fsd); d[b][h][2].tune (f + 15.0, fsd);
            }
        }
        inline void push (double x)
        {
            const double y = lp2.run (lp1.run (x));
            if (++cnt < dec) return;
            cnt = 0;
            for (auto& b : d) for (auto& h : b) for (auto& m : h) m.push (y, c);
            if (++rn >= 256) { rn = 0; for (auto& b : d) for (auto& h : b) for (auto& m : h) m.renorm(); }
        }
    };

    // free-decay segments of a band level (dB per frame) -> reverb time
    struct Decay
    {
        bool tracking = false;
        double ys = -120.0, prev = -120.0, peak = 0.0, low = 0.0, fitHi = 0.0, fitLo = 0.0;
        int k = 0, n = 0;
        double st = 0, sy = 0, stt = 0, sty = 0;
        double rtLog = 0.0;
        int segs = 0;
        void reset() { *this = Decay{}; }
        void push (double y, double floorDb, double hopSec)
        {
            ys = 0.5 * ys + 0.5 * y;
            if (! tracking && prev > floorDb + 20.0 && ys < prev - 0.3)
            {
                tracking = true; peak = prev; low = ys; k = 0; n = 0; st = sy = stt = sty = 0; fitHi = -1e9; fitLo = 1e9;
            }
            if (tracking)
            {
                ++k;
                const bool rising = ys > low + 2.0, atFloor = ys < floorDb + 6.0;
                if (! rising && ! atFloor && k < 600)
                {
                    low = std::min (low, ys);
                    if (peak - ys >= 8.0) { st += k; sy += ys; stt += (double) k * k; sty += k * ys; ++n; fitHi = std::max (fitHi, ys); fitLo = std::min (fitLo, ys); }
                }
                else
                {
                    if (n >= 6 && fitHi - fitLo >= 6.0)
                    {
                        const double den = n * stt - st * st;
                        if (den > 0)
                        {
                            const double slope = (n * sty - st * sy) / den;   // dB per frame
                            if (slope < 0)
                            {
                                const double rt = -60.0 / (slope / hopSec);
                                if (rt >= 0.08 && rt <= 4.0)
                                {
                                    const double lr = std::log (rt);
                                    rtLog = segs == 0 ? lr : rtLog + 0.15 * (lr - rtLog);
                                    ++segs;
                                }
                            }
                        }
                    }
                    tracking = false;
                }
            }
            prev = ys;
        }
        double rt() const { return segs >= 2 ? std::exp (rtLog) : 0.0; }
    };

    // pitch strength (normalised autocorrelation) of the channel mean at about 12 kHz
    struct Voicing
    {
        int dec = 4, cnt = 0, W = 240, lagMin = 24, lagMax = 200, mask = 2047;
        double fsv = 12000.0;
        Bq hp, lp1, lp2, notch[8];
        bool nOn[8] = {};
        std::vector<double> ring;
        long long count = 0;
        void prepare (double sr)
        {
            dec = std::max (1, (int) std::lround (sr / 12000.0));
            fsv = sr / dec;
            hp.setHp (sr, 70.0);
            lp1.setLp (sr, 0.36 * fsv, 0.5412); lp2.setLp (sr, 0.36 * fsv, 1.3066);
            ring.assign (2048, 0.0); mask = 2047;
            W = (int) std::lround (0.02 * fsv);
            lagMin = (int) (fsv / 500.0); lagMax = (int) std::ceil (fsv / 60.0);
            reset();
        }
        void reset()
        {
            hp.reset(); lp1.reset(); lp2.reset(); for (auto& b : notch) b.reset();
            std::fill (ring.begin(), ring.end(), 0.0); count = 0; cnt = 0;
        }
        inline void push (double x)
        {
            double y = x;
            for (int h = 0; h < 8; ++h) if (nOn[h]) y -= notch[h].run (y);
            y = lp2.run (lp1.run (hp.run (y)));
            if (++cnt >= dec) { cnt = 0; ring[(size_t) (count & mask)] = y; ++count; }
        }
        double strength (long long centreFull) const
        {
            long long e = centreFull / dec + W / 2;
            if (e > count) e = count;
            const long long s = e - W;
            if (s - lagMax < count - 2000 || s < lagMax) return 0.0;
            auto X = [this] (long long i) { return ring[(size_t) (i & mask)]; };
            double e1 = 0; for (long long i = s; i < e; ++i) e1 += X (i) * X (i);
            if (e1 < 1e-18) return 0.0;
            double e2 = 0; for (long long i = s - lagMin; i < e - lagMin; ++i) e2 += X (i) * X (i);
            double best = 0;
            for (int tau = lagMin; tau <= lagMax; ++tau)
            {
                double num = 0; for (long long i = s; i < e; ++i) num += X (i) * X (i - tau);
                const double r = num / std::sqrt (e1 * e2 + 1e-30);
                best = std::max (best, r);
                // slide the lagged energy one step further back
                e2 += X (s - tau - 1) * X (s - tau - 1) - X (e - tau - 1) * X (e - tau - 1);
                if (e2 < 0) e2 = 0;
            }
            return best;
        }
    };

    //==========================================================================
    class Dsp
    {
    public:
        using View = exo::View;
        static constexpr int D = 2;              // decision look-ahead, frames

        // commands (proc.command)
        enum Command { cmdResetAnalysis = 0, cmdRelearnNoise = 1 };

        Dsp() { for (int i = 0; i < kNumParams; ++i) last[i] = -1e30f; }

        void prepare (double sampleRate)
        {
            // Some hosts prepare a plugin again before every bounce: at the same rate, what it learned (noise, hum, speech level, room) stays
            const bool keep = noiseFrames > 0 && sampleRate == sr;
            const auto keepNz = Nz, keepSm = Sm, keepSm2 = Sm2, keepMin = msMin;
            const HumMeter keepHum = humIn;
            sr = sampleRate;
            N = sr <= 50000.0 ? 1024 : (sr <= 100000.0 ? 2048 : 4096);
            H = N / 4; K = N / 2 + 1;
            hopSec = H / sr;
            LAc = (int) std::lround (0.003 * sr);
            LAl = (int) std::lround (0.002 * sr);
            ND = N + D * H;
            latency = LAc + ND + LAl;
            clkMaxLen = (int) std::lround (0.0015 * sr);   // longest click; with pre, post and 28 samples after it fits in LAc
            clkPre = std::max (2, (int) std::lround (0.0003 * sr));
            clkPost = std::max (4, (int) std::lround (0.00025 * sr));
            fft.init (N);
            win.assign ((size_t) N, 0.0);
            for (int n = 0; n < N; ++n) win[(size_t) n] = std::sqrt (0.5 - 0.5 * std::cos (2 * kPi * n / N));
            cN = 4.0 / ((double) N * N);

            rawMask = nextPow2 (LAc + ND + 2) - 1;
            arCtx = std::min (1920, (int) std::lround (0.01 * sr));
            arBuf.assign ((size_t) (arCtx + clkMaxLen + 64), 0.0); arF = arBuf; arB = arBuf;
            arRhs.assign ((size_t) clkMaxLen + 64, 0.0); arBand.assign ((size_t) (clkMaxLen + 64) * 25, 0.0);
            arF.assign (arBuf.size() + 80, 0.0); arE = arF; arFill = arF;
            lpA.setLp (sr, 3000.0, 0.5412); lpB.setLp (sr, 3000.0, 1.3066);
            clkMask = nextPow2 (LAc + arCtx + clkMaxLen + 64) - 1;
            dryMask = nextPow2 (ND + 2) - 1;
            limMask = nextPow2 (LAl + 2) - 1;
            for (int c = 0; c < MaxCh; ++c)
            {
                raw[c].assign ((size_t) rawMask + 1, 0.0);
                clk[c].assign ((size_t) clkMask + 1, 0.0);
                dry[c].assign ((size_t) dryMask + 1, 0.0);
                inBuf[c].assign ((size_t) N, 0.0);
                ola[c].assign ((size_t) N, 0.0);
                outHop[c].assign ((size_t) H, 0.0);
                lim[c].assign ((size_t) limMask + 1, 0.0);
            }
            specRe.assign ((size_t) 4 * 4 * N, 0.0); specIm.assign ((size_t) 4 * 4 * N, 0.0);
            tmpRe.assign ((size_t) N, 0.0); tmpIm.assign ((size_t) N, 0.0);
            Pring.assign ((size_t) 4 * K, 0.0); Phist.assign ((size_t) 16 * K, 0.0);
            msMin.assign ((size_t) (K + 1) * kMsSubs, 0.0);
            msSubFrames = std::max (1, (int) std::lround (1.5 / kMsSubs / hopSec));
            for (auto* v : { &Sm, &Sm2, &Nz, &Gp, &gamP, &nrRed, &roomRed, &red, &red2, &pre, &G, &airW, &wEss, &wPlos, &rtOfBinBand })
                v->assign ((size_t) K + 1, 0.0);
            dqV.assign ((size_t) limMask + 2, 0.0); dqI.assign ((size_t) limMask + 2, 0);
            mHist.assign ((size_t) limMask + 1, 1.0);
            an.prepare (hopSec);
            an.v.latency = latency;
            humIn.prepare (sr);
            voicing.prepare (sr);
            chp1.setHp (sr, 3500.0, 0.5412); chp2.setHp (sr, 3500.0, 1.3066);
            cMc = 1.0 / (0.005 * sr);
            cPkDecay = std::exp (-1.0 / (0.03 * sr));
            pulseMin = (int) std::lround (0.0025 * sr); pulseMax = (int) std::lround (0.0125 * sr);
            hpMask = nextPow2 (pulseMax + clkMaxLen + 64) - 1; hpHist.assign ((size_t) hpMask + 1, 0.0); lfHist = hpHist;
            clf1.setLp (sr, 1000.0, 0.5412); clf2.setLp (sr, 1000.0, 1.3066);
            sinceVoicedMin = std::max (1, (int) std::lround (0.08 / hopSec));
            breathMinFrames = std::max (2, (int) std::lround (0.12 / hopSec));
            humGateFrames = (int) std::lround (0.2 / hopSec); presOnFrames = (int) std::lround (0.25 / hopSec); presOffFrames = (int) std::lround (1.0 / hopSec);
            rampStep = 1.0 / (0.02 * sr);
            goC = 1.0 - std::exp (-1.0 / (0.01 * sr));
            hdC = 1.0 - std::exp (-1.0 / (0.07 * sr));
            limRel = 1.0 - std::exp (-1.0 / (0.08 * sr));
            vt = &kVoiceTypes[voiceType]; setBands(); setAir();
            for (int i = 0; i < kNumParams; ++i) last[i] = -1e30f;
            wSm.assign ((size_t) K + 1, 0.0); wMin = wSm; stSum = wSm;
            if (keep) { Nz = keepNz; Sm = keepSm; Sm2 = keepSm2; msMin = keepMin; humIn = keepHum; restartKeepLearning(); }
            else reset();
        }

        void reset()
        {
            for (int c = 0; c < MaxCh; ++c)
            {
                std::fill (raw[c].begin(), raw[c].end(), 0.0); std::fill (clk[c].begin(), clk[c].end(), 0.0);
                std::fill (dry[c].begin(), dry[c].end(), 0.0); std::fill (inBuf[c].begin(), inBuf[c].end(), 0.0);
                std::fill (ola[c].begin(), ola[c].end(), 0.0); std::fill (outHop[c].begin(), outHop[c].end(), 0.0);
                std::fill (lim[c].begin(), lim[c].end(), 0.0);
                for (auto& b : notch[c]) b.reset();
            }
            resetLearned();
            resetAudioState();
            an.reset();
            an.v.latency = latency;
        }

        int getLatencySamples() const { return latency; }
        void setOutput (sk::OutMode m, double) { outMode = m; }
        void regenerate (unsigned int) {}
        void command (int c)
        {
            if (c == cmdResetAnalysis) { an.reset(); an.v.latency = latency; an.v.voiceType = voiceType; }
            else if (c == cmdRelearnNoise) { noiseFrames = 0; startLearning(); }
        }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i) if (v[i] != last[i]) { changed = true; break; }
            if (! changed) return;
            auto ch = [&] (int i) { return v[i] != last[i]; };
            const bool newVoice = ch (pVoiceType), newStrength = ch (pStrength);
            const bool jC = newStrength || ch (pMouthClicks), jB = newStrength || ch (pBreathReduce) || ch (pBreathNatural), jS = newStrength || ch (pDeEss), jP = newStrength || ch (pDePlosive);
            for (int i = 0; i < kNumParams; ++i) last[i] = v[i];

            const double S = std::clamp ((double) v[pStrength] / 100.0, 0.5, 2.0);   // Strength (2.0.0): 1 is the old behaviour
            depthDb = std::min (72.0, 0.48 * v[pHumDepth] * S);
            depthT = 1.0 - std::pow (10.0, -depthDb / 20.0);
            if (v[pHumDepth] <= 0.0f) { depthT = 0.0; depthDb = 0.0; }
            mains = (int) std::lround (v[pHumMains]);
            humHarm = std::clamp ((int) std::lround (v[pHumHarmonics]), 1, 8);
            hissT = std::min (1.4, v[pHissReduce] / 100.0 * std::sqrt (S));
            floorDbP = std::min (60.0, (double) v[pHissFloor] * S);
            keepAir = v[pKeepAir] / 100.0;
            breathDbP = std::min (45.0, (double) v[pBreathReduce] * S);
            natural = v[pBreathNatural] > 0.5f;
            clickAmt = std::min (1.0, v[pMouthClicks] / 100.0 * S);
            essT = std::min (1.3, v[pDeEss] / 100.0 * S);
            plosT = std::min (1.3, v[pDePlosive] / 100.0 * S);
            roomT = std::min (1.5, v[pRoomReduce] / 100.0 * S);
            roomEarly = v[pRoomMode] > 0.5f;
            evenT = v[pEvenOut] / 100.0;
            ceilLin = std::pow (10.0, v[pCeiling] / 20.0);
            if (v[pCeiling] >= 0.0f) ceilLin = 1.0;
            listen = v[pListen] > 0.5f;
            outT = v[pOutput] == 0.0f ? 1.0 : std::pow (10.0, v[pOutput] / 20.0);
            const int vtIdx = std::clamp ((int) std::lround (v[pVoiceType]), 0, kNumVoiceTypes - 1);
            if (vtIdx != voiceType || ! bandsReady) { voiceType = vtIdx; setBands(); }
            setAir();
            an.v.voiceType = voiceType;
            an.v.listening = listen;

            // what is still there, judged again with the new settings (up or down); another voice type hears other things, so it starts afresh
            if (newVoice) { an.resetRemain (kClicks); an.resetRemain (kBreaths); an.resetRemain (kHarshS); an.resetRemain (kPlosives); }
            else
            {
                if (jC) an.rejudge (kClicks, [this] (float x) { return clickAmt <= 0.0 || std::pow (10.0, x / 20.0) < vt->clickK * (1.5 - 0.6 * clickAmt); });
                if (jB) an.rejudge (kBreaths, [this] (float x) { return x - std::min (breathDbP, natural ? std::max (0.0, x + 36.0) : 99.0) > VerdictRules::breathLoudRelDb; });
                if (jS) an.rejudge (kHarshS, [this] (float x) { return x - std::min (18.0, essT * vt->essMul * x) > 3.0; });
                if (jP) an.rejudge (kPlosives, [this] (float x) { return x - (plosT > 0.0 ? std::min (30.0, plosT * (x + 8.0)) : 0.0) > 2.0; });
            }
        }

        // the kit's stereo entry
        inline void process (double inL, double inR, double* out)
        {
            const double in[MaxCh] = { inL, inR, 0, 0, 0, 0, 0, 0 };
            processMulti (in, 2, out);
        }

        // every input channel in kit order (L R C LFE Ls Rs Lsr Rsr); numIn = 1, 2, 6 or 8
        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int want = lay.channelsFor (numIn);
            if (want != nch) setChannels (want);
            double x[MaxCh];
            for (int c = 0; c < nch; ++c) x[c] = in[c];

            // raw input (for Listen) and the channel mean (detectors)
            const int rw = (int) (now & rawMask);
            double mono = 0;
            for (int c = 0; c < nch; ++c) { raw[c][(size_t) rw] = x[c]; mono += x[c]; }
            mono /= lay.count;
            humIn.push (mono);

            // CLICKS
            clickDetect (mono);
            const int cw = (int) (now & clkMask);
            for (int c = 0; c < nch; ++c) clk[c][(size_t) cw] = x[c];
            while (nRep > 0 && rep[0].at <= now)
            {
                repair (rep[0]);
                for (int i = 1; i < nRep; ++i) rep[i - 1] = rep[i];
                --nRep;
            }
            const int cr = (int) ((now - LAc) & clkMask);
            double xc[MaxCh], mc = 0;
            for (int c = 0; c < nch; ++c) { xc[c] = clk[c][(size_t) cr]; mc += xc[c]; }
            voicing.push (mc / lay.count);

            // HUM
            for (int h = 0; h < 8; ++h)
            {
                if (hd[h] != hdT[h])
                {
                    if (hd[h] == 0.0) for (int c = 0; c < nch; ++c) notch[c][h].reset();
                    hd[h] += (hdT[h] - hd[h]) * hdC;
                    if (std::abs (hdT[h] - hd[h]) < 1e-7) hd[h] = hdT[h];
                }
                if (hd[h] != 0.0)
                    for (int c = 0; c < nch; ++c) xc[c] -= hd[h] * notch[c][h].run (xc[c]);
            }

            // STFT input, and the same signal delayed by the STFT latency
            for (int c = 0; c < nch; ++c) { inBuf[c][(size_t) inPos] = xc[c]; dry[c][(size_t) (now & dryMask)] = xc[c]; }
            inPos = (inPos + 1) & (N - 1);

            double y[MaxCh];
            const int dr = (int) ((now - ND) & dryMask);
            for (int c = 0; c < nch; ++c)
            {
                const double d = dry[c][(size_t) dr];
                y[c] = wS == 0.0 ? d : d + wS * (outHop[c][(size_t) hopPos] - d);
            }
            if (wS != wST) { wS += wST > wS ? rampStep : -rampStep; if (wS < 0.0) wS = 0.0; if (wS > 1.0) wS = 1.0; if (std::abs (wS - wST) < rampStep) wS = wST; }

            // LEVEL, Output, Listen
            double ge = 1.0;
            if (evPrevLin != 1.0 || evLin != 1.0) ge = evPrevLin + (evLin - evPrevLin) * (hopPos + 1) / (double) H;
            if (go != outT) { go += (outT - go) * goC; if (std::abs (outT - go) < 1e-9) go = outT; }
            const double gy = ge * go;
            const int rr = (int) ((now - LAc - ND) & rawMask);
            double z[MaxCh];
            for (int c = 0; c < nch; ++c)
            {
                z[c] = gy == 1.0 ? y[c] : y[c] * gy;
                if (wL != 0.0)
                {
                    const double rem = (raw[c][(size_t) rr] - y[c]) * go;
                    z[c] += wL * (rem - z[c]);
                }
            }
            const double wLT = listen ? 1.0 : 0.0;
            if (wL != wLT) { wL += wLT > wL ? rampStep : -rampStep; if (wL < 0.0) wL = 0.0; if (wL > 1.0) wL = 1.0; }

            // look-ahead limiter (linked)
            double pk = 0; for (int c = 0; c < nch; ++c) pk = std::max (pk, std::abs (z[c]));
            const double r = pk > ceilLin ? ceilLin / pk : 1.0;
            const double g = limiterGain (r);
            const int lw = (int) (now & limMask), lr = (int) ((now - LAl) & limMask);
            double o[MaxCh];
            for (int c = 0; c < nch; ++c)
            {
                lim[c][(size_t) lw] = z[c];
                o[c] = g == 1.0 ? lim[c][(size_t) lr] : lim[c][(size_t) lr] * g;
            }

            for (int c = 0; c < sk::MaxOut; ++c) out[c] = 0.0;
            if (outMode == sk::OutMode::stereo || outMode == sk::OutMode::binaural)
            {
                if (nch == 1) { out[0] = out[1] = o[0]; }
                else if (nch == 2) { out[0] = o[0]; out[1] = o[1]; }
                else
                {
                    const double k = 0.70710678;
                    out[0] = o[0] + k * o[2] + k * o[4] + (nch > 6 ? k * o[6] : 0.0);
                    out[1] = o[1] + k * o[2] + k * o[5] + (nch > 6 ? k * o[7] : 0.0);
                }
            }
            else if (outMode == sk::OutMode::surround51 && nch == 8)
            {
                for (int c = 0; c < 6; ++c) out[c] = o[c];
                out[4] += 0.70710678 * o[6]; out[5] += 0.70710678 * o[7];
            }
            else if (nch == 1) { out[0] = out[1] = o[0]; }
            else
                for (int c = 0; c < nch; ++c) out[c] = o[c];

            if (++hopPos >= H) { hopPos = 0; doHop(); }
            ++now;
        }

        void fillView (View& v) const
        {
            v = an.v;
            v.sExcessDb = an.recentValue (kHarshS, false);
            v.plosStrengthDb = std::max (0.0f, an.recentValue (kPlosives, true));   // the strongest: a single pop left is one too many
            v.breathRelDb = an.recentValue (kBreaths, true);
        }

        // For offline renders: clears the audio path but keeps what was learned
        // (noise profile, hum lock, speech level, room decay), so a second pass starts clean.
        void restartKeepLearning()
        {
            for (int c = 0; c < MaxCh; ++c)
            {
                std::fill (raw[c].begin(), raw[c].end(), 0.0); std::fill (clk[c].begin(), clk[c].end(), 0.0);
                std::fill (dry[c].begin(), dry[c].end(), 0.0); std::fill (inBuf[c].begin(), inBuf[c].end(), 0.0);
                std::fill (ola[c].begin(), ola[c].end(), 0.0); std::fill (outHop[c].begin(), outHop[c].end(), 0.0);
                std::fill (lim[c].begin(), lim[c].end(), 0.0);
                for (auto& b : notch[c]) b.reset();
            }
            resetAudioState();
            if (noiseFrames == 0) startLearning();   // nothing learned: not half a look carried over either
            an.reset(); an.v.latency = latency; an.v.voiceType = voiceType;
        }

        // For offline renders: the learned noise, to look at (nullptr while nothing is known or in a gap) and to put back
        const std::vector<double>* noiseProfile() const { return noiseFrames > 0 && soundRun > 4 ? &Nz : nullptr; }
        void setNoiseProfile (const std::vector<double>& p) { if (p.size() == Nz.size()) setProfile (p, 1.0, p.data()); }

        int fftSize() const { return N; }
        double hopSeconds() const { return hopSec; }
        int channels() const { return nch; }
        // the kit says which slots the host has (quad = L R Ls Rs: the empty centre and LFE do not dilute the detectors)
        void setLayoutMask (int mask) { lay.set (mask); if (lay.nch != nch) setChannels (lay.nch); }

    private:
        //======================================================================
        void setChannels (int n)
        {
            nch = n; nPairs = (n + 1) / 2;
            for (int c = 0; c < MaxCh; ++c)
            {
                std::fill (raw[c].begin(), raw[c].end(), 0.0); std::fill (clk[c].begin(), clk[c].end(), 0.0);
                std::fill (dry[c].begin(), dry[c].end(), 0.0); std::fill (inBuf[c].begin(), inBuf[c].end(), 0.0);
                std::fill (ola[c].begin(), ola[c].end(), 0.0); std::fill (outHop[c].begin(), outHop[c].end(), 0.0);
                std::fill (lim[c].begin(), lim[c].end(), 0.0);
                for (auto& b : notch[c]) b.reset();
            }
        }

        // Bands (bins) from the voice type
        void setBands()
        {
            const VoiceType& t = kVoiceTypes[voiceType];
            vt = &t;
            auto bin = [this] (double f) { return std::clamp ((int) std::lround (f * N / sr), 0, K - 1); };
            bE0 = bin (100.0); bE1 = bin (std::min (10000.0, 0.45 * sr)); bF0 = bin (300.0);
            bLf0 = bin (20.0); bLf1 = std::max (bLf0, bin (t.plosHz));
            bMid0 = bin (300.0); bMid1 = bin (3000.0);
            bEss0 = bin (t.essHz / 1.7); bEss1 = bin (std::min (t.essHz * 1.7, 0.45 * sr));
            bBr0 = bin (t.breathLo); bBr1 = bin (t.breathHi);
            bHf0 = bin (4000.0); bHf1 = bin (std::min (10000.0, 0.45 * sr));
            bRt0 = bin (500.0); bRt1 = bin (4000.0);
            const double edges[5] = { 250.0, 1000.0, 2000.0, 4000.0, 8000.0 };
            for (int b = 0; b < 4; ++b) { bandLo[b] = bin (edges[b]); bandHi[b] = bin (std::min (edges[b + 1], 0.45 * sr)); }
            // de-ess weights: flat in the band with one-third-octave raised-cosine skirts
            for (int k = 0; k < K; ++k)
            {
                const double f = k * sr / N;
                const double lo = t.essHz / 1.7, hi = t.essHz * 1.7;
                double w = 0;
                if (f >= lo && f <= hi) w = 1;
                else if (f < lo && f > lo / 1.26) w = 0.5 - 0.5 * std::cos (kPi * std::log (f / (lo / 1.26)) / std::log (1.26));
                else if (f > hi && f < hi * 1.26) w = 0.5 + 0.5 * std::cos (kPi * std::log (f / hi) / std::log (1.26));
                wEss[(size_t) k] = w;
                // de-plosive: flat to plosHz, raised-cosine skirt to 2 x plosHz
                double wp = 0;
                if (f <= t.plosHz) wp = 1;
                else if (f < 2 * t.plosHz) wp = 0.5 + 0.5 * std::cos (kPi * std::log2 (f / t.plosHz));
                wPlos[(size_t) k] = wp;
                rtOfBinBand[(size_t) k] = f < 1000.0 ? 0 : (f < 2000.0 ? 1 : (f < 4000.0 ? 2 : 3));
            }
            bandsReady = true;
            humCoefsDirty = true;
        }
        void setAir()
        {
            if (vt == nullptr) return;
            for (int k = 0; k < K; ++k)
            {
                const double f = k * sr / N, a0 = vt->airHz, a1 = vt->airHz * 1.5;
                const double ramp = f <= a0 ? 0.0 : (f >= a1 ? 1.0 : (f - a0) / (a1 - a0));
                airW[(size_t) k] = 1.0 - keepAir * ramp;
            }
        }

        void resetLearned()
        {
            std::fill (Nz.begin(), Nz.end(), 0.0); std::fill (Sm.begin(), Sm.end(), 0.0); std::fill (Sm2.begin(), Sm2.end(), 0.0);
            std::fill (msMin.begin(), msMin.end(), 0.0); msCount = 0; msSlot = 0;
            noiseFrames = 0; startLearning();
            humIn.reset();
            for (auto& s : hsIn) s = HumStats{};
            humBase = 0; gateFrames = 0;
            for (auto& a : accR) a = 0;
            for (auto& a : accI) a = 0;
            for (auto& a : prvR) a = 0;
            for (auto& a : prvI) a = 0;
            sl = -120.0; slValid = false;
            for (auto& d : decIn) d.reset();
            decInB.reset(); decOut.reset();
            Ls = Lt = -120.0; evInit = false;
            lfAvgDb = -120.0;
            floorOutDb = -120.0; floorOutP = 0.0;
        }

        void resetAudioState()
        {
            std::fill (specRe.begin(), specRe.end(), 0.0); std::fill (specIm.begin(), specIm.end(), 0.0);
            std::fill (Pring.begin(), Pring.end(), 0.0); std::fill (Phist.begin(), Phist.end(), 0.0);
            std::fill (Gp.begin(), Gp.end(), 1.0); std::fill (gamP.begin(), gamP.end(), 1.0);
            std::fill (nrRed.begin(), nrRed.end(), 0.0); std::fill (roomRed.begin(), roomRed.end(), 0.0);
            for (auto& f : feat) f = Feat{};
            now = 0; inPos = 0; hopPos = 0; frameCount = 0;
            for (auto& h : hd) h = 0.0;
            for (auto& h : hdT) h = 0.0;
            voicing.reset();
            chp1.reset(); chp2.reset(); cState = 0; cM = 1e-10; cPk = 0; cCool = 0; nRep = 0; std::fill (hpHist.begin(), hpHist.end(), 0.0); std::fill (lfHist.begin(), lfHist.end(), 0.0); clf1.reset(); clf2.reset();
            hissA = breathA = essA = plosA = roomA = 0.0;
            wS = wST = 0.0; wL = listen ? 1.0 : 0.0;
            bgr = egr = pgr = 0.0;
            evGainDb = 0.0; evLin = evPrevLin = 1.0; go = outT;
            gL = 1.0; dqH = dqT = 0; redSum = 0.0; redCount = 0; mPos = 0;
            std::fill (mHist.begin(), mHist.end(), 1.0);
            sOn = pOn = bOn = false; sinceVoiced = 1000; sinceActive = 1000;
            peakRecent = -120.0;
            repairsRecent = 0.0;
        }

        //======================================================================
        // limiter: min over the last LAl + 1 required gains, then their moving average (never above any of them)
        inline double limiterGain (double r)
        {
            const int Lw = LAl + 1, cap = limMask + 2;
            while (dqH != dqT && dqV[(size_t) ((dqT - 1 + cap) % cap)] >= r) dqT = (dqT - 1 + cap) % cap;
            dqV[(size_t) dqT] = r; dqI[(size_t) dqT] = now; dqT = (dqT + 1) % cap;
            while (dqI[(size_t) dqH] <= now - Lw) dqH = (dqH + 1) % cap;
            const double m = dqV[(size_t) dqH];
            const double old = mHist[(size_t) mPos];
            mHist[(size_t) mPos] = m; mPos = (mPos + 1) % Lw;
            if (old < 1.0) { redSum -= 1.0 - old; --redCount; }
            if (m < 1.0) { redSum += 1.0 - m; ++redCount; }
            if (redCount == 0) redSum = 0.0;
            const double avg = redCount == 0 ? 1.0 : 1.0 - redSum / Lw;
            if (avg <= gL) gL = avg;
            else
            {
                gL += (avg - gL) * limRel;
                if (avg >= 1.0 && 1.0 - gL < 1e-7) gL = 1.0;
                if (gL > avg) gL = avg;
            }
            return gL;
        }

        //======================================================================
        // CLICKS: 4th-order high-pass of the channel mean against a robust running level
        inline void clickDetect (double mono)
        {
            const double e = chp2.run (chp1.run (mono));
            const double a = std::abs (e);
            hpHist[(size_t) (now & hpMask)] = e;
            lfHist[(size_t) (now & hpMask)] = clf2.run (clf1.run (mono));
            const double Ka = vt != nullptr ? vt->clickK : 10.0;
            if (cState == 0)
            {
                if (cCool > 0) --cCool;
                // a click stands out against the mean level AND against the recent peaks
                // (so the glottal pulses of voiced speech, which repeat, never count)
                if (cCool == 0 && a > Ka * cM && a > kClickPeakK * Ka * cPk && a > kClickAbs)
                {
                    cState = 1; cStart = now - clkPre; cPeak = a; cPeakAt = now; cMF = cM; cPkF = cPk; cBelow = 0;
                }
                else
                {
                    cM += cMc * (std::min (a, 3.0 * cM) - cM);
                    if (cM < 1e-10) cM = 1e-10;
                    cPk = std::max (a, cPk * cPkDecay);
                }
            }
            else
            {
                if (a > cPeak) { cPeak = a; cPeakAt = now; }
                if (a < std::max ({ 3.0 * cMF, 0.05 * cPeak, 0.8 * cPkF })) ++cBelow; else cBelow = 0;   // back to the level around it (a voice's own pulses included)
                if (cBelow >= 16)
                {
                    const long long end = now - 16 + clkPost;
                    // a voice's pulses repeat: a peak nearly as big one pitch period (2.5 to 12.5 ms) earlier means
                    // this is the next pulse of a voice getting louder, not a click
                    double prev = 0;
                    for (long long q = cPeakAt - pulseMax; q <= cPeakAt - pulseMin; ++q) prev = std::max (prev, std::abs (hpHist[(size_t) (q & hpMask)]));
                    // and a voice starting brings a big rise of its low band with it; a click is mostly high band
                    double eHf = 0, eLf = 0, eLfBefore = 0;
                    for (long long q = cStart; q < end; ++q) { const double h = hpHist[(size_t) (q & hpMask)], l = lfHist[(size_t) (q & hpMask)]; eHf += h * h; eLf += l * l; }
                    for (long long q = cStart - pulseMax; q < cStart; ++q) { const double l = lfHist[(size_t) (q & hpMask)]; eLfBefore += l * l; }
                    const double lenR = (double) std::max (1LL, end - cStart);
                    const bool onset = eLf / lenR > 9.0 * eLfBefore / pulseMax && eLf > 2.0 * eHf;
                    const bool pulse = cPeak < kPulseRatio * prev || onset;
                    const double ratio = pulse ? 0.0 : std::min (cPeak / cMF, cPeak / (kClickPeakK * cPkF + 1e-30));
                    const double Kr = Ka * (1.5 - 0.6 * clickAmt);
                    const bool fix = clickAmt > 0.0 && ratio >= Kr && nRep < 8;
                    if (fix) { rep[nRep++] = { cStart, end, end + 28, cPeak }; repairsRecent += 1.0; }
                    if (! pulse) an.addEvent (kClicks, ! fix, (float) (20.0 * std::log10 (ratio)));
                    cState = 0; cCool = (int) (0.002 * sr);
                }
                else if (now - cStart > clkMaxLen + 16 + clkPre)
                {
                    cM = std::max (cM, cPeak / Ka);    // not a click: a sound starting
                    cPk = std::max (cPk, cPeak);
                    cState = 0; cCool = (int) (0.005 * sr);
                }
            }
        }

        struct Rep { long long a, b, at; double peak; };

        // Click repair, in every channel. In a pause: least-squares AR interpolation (LSAR) of the gap
        // (AR order 24, least squares on the 10 ms before it). Over loud sound, where an AR guess can miss
        // a glottal pulse, the click's band is cut instead: a zero-phase 3 kHz low-pass over the gap,
        // faded in and out (the voice loses its top for about a millisecond).
        static constexpr int kArOrder = 24;

        // LSAR fill of sig[L .. L + len) from its surroundings; false = could not (caller falls back)
        bool lsar (const double* sig, int L, int len, int tot, double* fill)
        {
            constexpr int P = kArOrder;
            double* e = arB.data(); double* z = arE.data();
            double phi[P + 1][P + 1];
            for (int j = 0; j <= P; ++j) { double sum = 0; for (int n = P; n < L; ++n) sum += sig[n] * sig[n - j]; phi[0][j] = sum; }
            for (int i = 1; i <= P; ++i)
                for (int j = i; j <= P; ++j)
                    phi[i][j] = phi[i - 1][j - 1] + sig[P - i] * sig[P - j] - sig[L - i] * sig[L - j];
            double M[P][P], A[P + 1] = {}, y[P];
            double tr = 0; for (int i = 1; i <= P; ++i) tr += phi[i][i];
            if (! (tr > 1e-24)) return false;
            const double reg = 1e-7 * tr / P;
            for (int i = 0; i < P; ++i) for (int j = 0; j <= i; ++j) M[i][j] = phi[j + 1][i + 1] + (i == j ? reg : 0.0);
            for (int i = 0; i < P; ++i)       // Cholesky, lower triangle in place
                for (int j = 0; j <= i; ++j)
                {
                    double sum = M[i][j];
                    for (int k = 0; k < j; ++k) sum -= M[i][k] * M[j][k];
                    if (i == j) { if (! (sum > 0)) return false; M[i][i] = std::sqrt (sum); }
                    else M[i][j] = sum / M[j][j];
                }
            for (int i = 0; i < P; ++i) { double sum = phi[0][i + 1]; for (int k = 0; k < i; ++k) sum -= M[i][k] * y[k]; y[i] = sum / M[i][i]; }
            for (int i = P - 1; i >= 0; --i) { double sum = y[i]; for (int k = i + 1; k < P; ++k) sum -= M[k][i] * A[k + 1]; A[i + 1] = sum / M[i][i]; }
            // the missing samples that make the prediction error over the gap (and P after it) smallest
            double cf[P + 1]; cf[0] = 1.0; for (int j = 1; j <= P; ++j) cf[j] = -A[j];
            double Rr[P + 1];
            for (int d = 0; d <= P; ++d) { double sum = 0; for (int m = 0; m + d <= P; ++m) sum += cf[m] * cf[m + d]; Rr[d] = sum; }
            for (int i = 0; i < tot; ++i) z[i] = (i >= L && i < L + len) ? 0.0 : sig[i];
            for (int nn = L; nn < L + len + P && nn < tot; ++nn) { double sum = 0; for (int m = 0; m <= P; ++m) sum += cf[m] * z[nn - m]; e[nn] = sum; }
            double* rhs = arRhs.data(); double* Lb = arBand.data();
            for (int i = 0; i < len; ++i) { double sum = 0; for (int m = 0; m <= P && L + i + m < tot; ++m) sum += cf[m] * e[L + i + m]; rhs[i] = -sum; }
            const double dreg = Rr[0] * 1e-9 + 1e-30;
            auto LB = [&] (int i, int j) -> double& { return Lb[(size_t) i * (P + 1) + (size_t) (i - j)]; };
            for (int i = 0; i < len; ++i)
                for (int j = std::max (0, i - P); j <= i; ++j)
                {
                    double sum = Rr[i - j] + (i == j ? dreg : 0.0);
                    for (int k = std::max (0, i - P); k < j; ++k) sum -= LB (i, k) * LB (j, k);
                    if (i == j) { if (! (sum > 0)) return false; LB (i, i) = std::sqrt (sum); }
                    else LB (i, j) = sum / LB (j, j);
                }
            for (int i = 0; i < len; ++i) { double sum = rhs[i]; for (int k = std::max (0, i - P); k < i; ++k) sum -= LB (i, k) * rhs[k]; rhs[i] = sum / LB (i, i); }
            for (int i = len - 1; i >= 0; --i) { double sum = rhs[i]; for (int k = i + 1; k <= std::min (len - 1, i + P); ++k) sum -= LB (k, i) * rhs[k]; rhs[i] = sum / LB (i, i); }
            for (int i = 0; i < len; ++i) fill[i] = rhs[i];
            return true;
        }

        void repair (const Rep& r)
        {
            const int len = (int) (r.b - r.a);
            if (len <= 0 || len > clkMaxLen + clkPre + clkPost || r.at - r.a >= LAc) return;
            const int L = arCtx, R = kArOrder + 4, tot = L + len + R;
            if (tot + 80 > (int) arF.size()) return;
            double* buf = arBuf.data(); double* lo = arF.data(); double* fill = arFill.data();
            for (int c = 0; c < nch; ++c)
            {
                auto& rg = clk[c];
                for (int i = 0; i < tot; ++i) buf[i] = rg[(size_t) ((r.a - L + i) & clkMask)];
                double peakCtx = 0; for (int i = 0; i < L; ++i) peakCtx = std::max (peakCtx, std::abs (buf[i]));
                for (int i = L + len; i < tot; ++i) peakCtx = std::max (peakCtx, std::abs (buf[i]));
                const double lim2 = 2.0 * peakCtx + 1e-9;
                const double x0 = buf[L - 1], x1 = buf[L + len];
                double ctx = 0; for (int i = 0; i < L; ++i) ctx += buf[i] * buf[i];
                ctx = std::sqrt (ctx / L);
                if (ctx <= 0.1 * r.peak)
                {
                    // a pause: interpolate the whole signal
                    if (! lsar (buf, L, len, tot, fill))
                        for (int i = 0; i < len; ++i) fill[i] = x0 + (x1 - x0) * (i + 1) / (len + 1);
                    for (int i = 0; i < len; ++i) rg[(size_t) ((r.a + i) & clkMask)] = std::clamp (fill[i], -lim2, lim2);
                    continue;
                }
                // loud: zero-phase low-pass (forward, then backward over an odd reflection of the end)
                const int pad = 64, T = tot + pad, ramp = std::min (4, len / 4);
                for (int i = 0; i < tot; ++i) lo[i] = buf[i];
                for (int k = 1; k <= pad; ++k) lo[tot - 1 + k] = 2.0 * buf[tot - 1] - buf[std::max (0, tot - 1 - k)];
                Bq q1 = lpA, q2 = lpB;
                for (int i = 0; i < 64; ++i) q2.run (q1.run (2.0 * buf[0] - buf[std::min (tot - 1, 64 - i)]));   // settle on an odd reflection of the start
                for (int i = 0; i < T; ++i) lo[i] = q2.run (q1.run (lo[i]));
                q1.reset(); q2.reset();
                for (int i = 0; i < 16; ++i) q2.run (q1.run (lo[T - 1]));
                for (int i = T - 1; i >= 0; --i) lo[i] = q2.run (q1.run (lo[i]));
                for (int i = 0; i < len; ++i)
                {
                    const int nn = L + i;
                    const double w = i < ramp ? (i + 1.0) / (ramp + 1.0) : (i >= len - ramp ? (len - i) / (ramp + 1.0) : 1.0);
                    rg[(size_t) ((r.a + i) & clkMask)] = std::clamp (buf[nn] + w * (lo[nn] - buf[nn]), -lim2, lim2);
                }
            }
        }

        //======================================================================
        struct Feat
        {
            double E = 0, Edb = -120, lfDb = -120, midDb = -120, essDb = -120, brbDb = -120, hfDb = -120, floorE = 0, floorDb = -120;
            double ps = 0, essX = -99, plosX = -99, slAt = -120;
            bool active = false, quiet = false, voiced = false, breathCand = false, gap = false;
        };
        struct HumStats { double C[2][8] = {}, S[2][8] = {}, lC[2][8] = {}, lS[2][8] = {}; bool pres[2][8] = {}; int hold[2][8] = {}; long long n = 0; };

        double bandE (const double* P, int a, int b) const { double s = 0; for (int k = a; k <= b; ++k) s += P[k]; return cN * s; }

        void doHop()
        {
            const long long t = frameCount++;
            const int slot = (int) (t & 3);

            // smoothed amounts (per frame)
            auto sm = [] (double& a, double target) { a += (target - a) * 0.3; if (std::abs (target - a) < 1e-4) a = target; };
            sm (hissA, hissT); sm (breathA, vt->breathOn ? breathDbP : 0.0); sm (essA, essT * vt->essMul); sm (plosA, plosT); sm (roomA, roomT);
            wST = (hissT > 0 || (breathDbP > 0 && vt->breathOn) || (essT > 0 && vt->essMul > 0) || plosT > 0 || roomT > 0) ? 1.0 : 0.0;

            // 1. FFT of the newest frame, every channel pair
            for (int p = 0; p < nPairs; ++p)
            {
                double* re = &specRe[(size_t) ((slot * 4 + p) * N)];
                double* im = &specIm[(size_t) ((slot * 4 + p) * N)];
                const int ca = 2 * p, cb = 2 * p + 1;
                for (int n = 0; n < N; ++n)
                {
                    const int idx = (inPos + n) & (N - 1);
                    re[n] = win[(size_t) n] * inBuf[ca][(size_t) idx];
                    im[n] = cb < nch ? win[(size_t) n] * inBuf[cb][(size_t) idx] : 0.0;
                }
                fft.run (re, im, false);
            }
            double* P = &Pring[(size_t) (slot * K)];
            for (int k = 0; k < K; ++k)
            {
                double acc = 0;
                const int kk = (N - k) & (N - 1);
                for (int p = 0; p < nPairs; ++p)
                {
                    const double* re = &specRe[(size_t) ((slot * 4 + p) * N)];
                    const double* im = &specIm[(size_t) ((slot * 4 + p) * N)];
                    acc += 0.5 * (re[k] * re[k] + im[k] * im[k] + re[kk] * re[kk] + im[kk] * im[kk]);
                }
                P[k] = acc / nch;
            }

            // 2. features of frame t
            Feat& F = feat[t & 7];
            F = Feat{};
            F.E = bandE (P, bE0, bE1); F.Edb = dbp (F.E);
            F.lfDb = dbp (bandE (P, bLf0, bLf1)); F.midDb = dbp (bandE (P, bMid0, bMid1));
            F.essDb = dbp (bandE (P, bEss0, bEss1));
            const double brE = bandE (P, bBr0, bBr1);
            F.brbDb = dbp (brE); F.hfDb = dbp (bandE (P, bHf0, bHf1));
            F.floorE = bandE (Nz.data(), bE0, bE1); F.floorDb = dbp (F.floorE);
            const bool learned = noiseFrames > 0;
            F.active = learned && F.E > F.floorE * 7.94;          // 9 dB over the floor
            F.quiet = ! learned || F.E < F.floorE * 2.51;         // within 4 dB of it
            if (F.E > F.floorE * 3.98 || ! learned) F.ps = voicing.strength ((long long) (now + 1 - N / 2));
            F.voiced = F.active && F.ps > vt->voicedThr;
            sinceVoiced = F.voiced ? 0 : sinceVoiced + 1;
            sinceActive = F.active ? 0 : sinceActive + 1;
            // speech level: voiced frames, and any active frame near the level (reverberant or rough
            // voices are not always voiced); rises faster than it falls, so quiet sounds barely pull it
            // (and only frames near the recent peak: a decaying tail must not drag it down)
            peakRecent = std::max (F.Edb, peakRecent - 10.0 * hopSec);
            if ((F.voiced || (F.active && slValid && F.Edb > sl - 10.0)) && F.Edb > peakRecent - 20.0)
            {
                if (! slValid) { sl = F.Edb; slValid = true; }
                else if (F.Edb > sl - 15.0) sl += (F.Edb > sl ? 0.05 : 0.01) * (F.Edb - sl);
            }
            F.slAt = sl;
            if (slValid && vt->essMul > 0 && F.essDb > F.midDb - 3.0 && F.active)
                F.essX = F.essDb - (sl + vt->essThrDb);
            {
                const double ref = slValid ? sl : -40.0;
                const double x = std::min ({ F.lfDb - (F.midDb + 6.0 + vt->plosThrDb), F.lfDb - (lfAvgDb + 9.0 + vt->plosThrDb), F.lfDb - (ref - 15.0) });
                F.plosX = F.active ? x : -99.0;
                if (F.plosX <= 0.0) lfAvgDb = lfAvgDb < -119.0 ? F.lfDb : lfAvgDb + 0.1 * (F.lfDb - lfAvgDb);
            }
            F.breathCand = vt->breathOn && slValid && ! F.voiced && F.ps < vt->voicedThr
                        && F.E > F.floorE * 2.0 && F.Edb < sl + vt->breathRelDb
                        && F.hfDb < F.brbDb - 3.0 && brE > 0.4 * F.E && sinceVoiced >= sinceVoicedMin;

            // 3. noise profile (see learnNoise)
            learnNoise (P, F, t);

            // 4. hum: statistics in the quiet parts, mains choice, drift, notches
            humHop (! F.active && sinceActive >= humGateFrames && soundRun >= humGateFrames);   // (digital silence says nothing about the hum)

            // 5. room decay (input)
            if (learned)
            {
                for (int b = 0; b < 4; ++b) decIn[b].push (dbp (bandE (P, bandLo[b], bandHi[b])), dbp (bandE (Nz.data(), bandLo[b], bandHi[b])), hopSec);
                decInB.push (dbp (bandE (P, bRt0, bRt1)), dbp (bandE (Nz.data(), bRt0, bRt1)), hopSec);
            }

            // 6. frame u = t - D: gains, synthesis
            if (t >= D) processFrame (t - D, t);
            for (int c = 0; c < nch; ++c)
            {
                auto& o = ola[c];
                for (int n = 0; n < H; ++n) outHop[c][(size_t) n] = o[(size_t) n];
                std::copy (o.begin() + H, o.end(), o.begin());
                std::fill (o.end() - H, o.end(), 0.0);
            }
        }

        // The noise profile. At the start (and after RELEARN) nothing is taken away until a noise has been heard: a steady stretch
        // that is not a voice (0.1 s is enough), or, when none comes (a clip that starts on a word, a droning machine), the quietest
        // moments of the first 1.5 s of sound, bin by bin. From then on a tracker follows the noise where the frame looks like
        // noise, held under a minimum-statistics bound (the lowest smoothed power of the last 1.5 s), so speech that never stops
        // (reverberant, rough or whispered voices) cannot pull the profile up.
        // Silence between clips is not a quieter room: digital silence never counts, and a sudden drop of 20 dB (a gate, dither) is
        // believed only after 5 s. If the noise then comes back at about its old level,
        // the first steady stretch of it is learned outright.
        void startLearning() { wCount = 0; stRun = 0; soundRun = 0; cutRun = 0; afterGap = false; }
        void setProfile (const std::vector<double>& from, double k, const double* P)
        {
            for (int b = 0; b < K; ++b)
            {
                const double nz = std::max (1e-24, from[(size_t) b] * k);
                Nz[(size_t) b] = nz; Sm[(size_t) b] = nz / kNoiseBias; Sm2[(size_t) b] = std::min (nz, P[b]);
                for (int q = 0; q < kMsSubs; ++q) msMin[(size_t) (b * kMsSubs + q)] = nz / kMinToMean;
            }
            noiseFrames = std::max (noiseFrames, 1LL);
        }
        void learnNoise (const double* P, Feat& F, long long t)
        {
            const bool learned = noiseFrames > 0;
            const bool dropped = learned && F.E < 0.01 * F.floorE;
            const bool hits = vt == &kVoiceTypes[5];   // SFX hits
            if (dropped) { if (++cutRun == 1) lostE = F.floorE; } else if (F.E > 0.1 * F.floorE) cutRun = 0;
            // SFX hits keep nothing over a gap: there each clip is a sound of its own, often a noisy one
            F.gap = (F.E < kSilenceE || (dropped && cutRun < (long long) (5.0 / hopSec))) && ! (learned && hits);
            soundRun = F.gap ? 0 : soundRun + 1;
            if (dropped && ! F.gap && ! hits) afterGap = true;   // the drop was believed, so the noise it knew is gone
            if (t < 4 || soundRun <= 4) { stRun = 0; return; }   // the first frames of a sound still hold some of the silence

            // a steady stretch that is not a voice
            if (! learned || afterGap)
            {
                const bool still = stRun > 0 && F.E < 2.5 * stE && F.E > 0.4 * stE;
                if (F.ps > 0.35) stRun = 0;
                else
                {
                    if (! still) { stRun = 0; stE = F.E; }
                    ++stRun;
                    stE += (F.E - stE) / (double) stRun;
                    for (int k = 0; k < K; ++k) stSum[(size_t) k] = stRun == 1 ? P[k] : stSum[(size_t) k] + P[k];
                }
                if (learned && (stE > 4.0 * lostE || stE < 0.25 * lostE)) stRun = 0;   // only the noise that was lost comes back at once
                if (stRun >= (long long) std::ceil ((learned ? 0.25 : 0.1) / hopSec))
                {
                    setProfile (stSum, 1.0 / (double) stRun, P);
                    afterGap = false; stRun = 0;
                    return;
                }
            }
            if (! learned)
            {
                for (int k = 0; k < K; ++k)
                {
                    double& a = wSm[(size_t) k]; double& m = wMin[(size_t) k];
                    if (wCount == 0) { a = P[k]; m = 1e30; }
                    a = 0.85 * a + 0.15 * P[k];
                    if (wCount > 12) m = std::min (m, a);
                }
                if (++wCount > (long long) (1.5 / hopSec)) setProfile (wMin, kMinToMean, P);
                return;
            }

            const double up = hopSec / 0.5;
            const double creep = std::pow (10.0, 6.0 * hopSec / 10.0);
            if (F.gap) return;
            const bool newSub = ++msCount >= msSubFrames;
            if (newSub) { msCount = 0; msSlot = (msSlot + 1) % kMsSubs; }
            for (int k = 0; k < K; ++k)
            {
                double& s = Sm[(size_t) k];
                double& s2 = Sm2[(size_t) k];
                double& nz = Nz[(size_t) k];
                double* mins = &msMin[(size_t) k * kMsSubs];
                s = 0.7 * s + 0.3 * P[k];
                s2 = 0.85 * s2 + 0.15 * P[k];
                if (newSub) mins[msSlot] = s2; else mins[msSlot] = std::min (mins[msSlot], s2);
                double mn = mins[0]; for (int q = 1; q < kMsSubs; ++q) mn = std::min (mn, mins[q]);
                const double cap = mn * kMinStatBias;
                const double est = s * kNoiseBias;
                if (est < 0.3 * nz) nz = 0.7 * nz + 0.3 * est;
                else if (est < 3.0 * nz) nz += up * (est - nz);
                else nz *= creep;
                if (nz > cap) nz = std::max (cap, 0.0);
                if (nz < 1e-24) nz = 1e-24;
            }
            ++noiseFrames;
        }

        void humHop (bool gate)
        {
            const double cH = 1.0 - std::exp (-hopSec / 1.0);
            auto upd = [&] (HumStats& s, const HumMeter& m)
            {
                for (int b = 0; b < 2; ++b)
                    for (int h = 0; h < 8; ++h)
                    {
                        // averaged in dB (a geometric mean): a stray loud moment cannot fake or hide a hum
                        const double lc = std::log (m.d[b][h][0].pow() + 1e-30), ls = std::log (0.5 * (m.d[b][h][1].pow() + m.d[b][h][2].pow()) + 1e-30);
                        s.lC[b][h] = s.n == 0 ? lc : s.lC[b][h] + cH * (lc - s.lC[b][h]);
                        s.lS[b][h] = s.n == 0 ? ls : s.lS[b][h] + cH * (ls - s.lS[b][h]);
                        s.C[b][h] = std::exp (s.lC[b][h]); s.S[b][h] = std::exp (s.lS[b][h]);
                    }
            };
            HumStats& si = hsIn[0];
            if (gate) { upd (si, humIn); ++si.n; ++gateFrames; }
            if (gate && gateFrames > 40)
                for (int b = 0; b < 2; ++b)
                    for (int h = 0; h < 8; ++h)
                    {
                        const double ratio = si.C[b][h] / (si.S[b][h] + 1e-30);
                        bool& pr = si.pres[b][h];
                        int& hold = si.hold[b][h];
                        const bool want = pr ? ratio >= 8.0 : (ratio > 100.0 && si.C[b][h] > 1e-12);
                        hold = want == pr ? 0 : hold + 1;
                        if (hold >= (pr ? presOffFrames : presOnFrames)) { pr = want; hold = 0; }
                    }
            double score[2] = { 0, 0 };
            for (int b = 0; b < 2; ++b) for (int h = 0; h < 8; ++h) if (si.pres[b][h]) score[b] += si.C[b][h];
            int nb = humBase;
            if (mains == 1) nb = 1;
            else if (mains == 2) nb = 2;
            else
            {
                if (humBase == 0) { if (score[0] > 0 || score[1] > 0) nb = score[0] >= score[1] ? 1 : 2; }
                else
                {
                    const int cur = humBase - 1, oth = 1 - cur;
                    if (score[cur] <= 0 && score[oth] <= 0) nb = 0;
                    else if (score[oth] > 4.0 * score[cur]) nb = oth + 1;
                }
            }
            if (nb != humBase)
            {
                humBase = nb; humCoefsDirty = true;
                for (auto& a : accR) a = 0;
                for (auto& a : accI) a = 0;
                for (int q = 0; q < 2; ++q) if (q != humBase - 1 && humIn.off[q] != 0.0) { humIn.off[q] = 0.0; humIn.tune (q); }
            }

            // drift: phase advance of each found harmonic between frames
            if (humBase != 0)
            {
                const int b = humBase - 1;
                double wsum = 0, dsum = 0;
                for (int h = 0; h < 8; ++h)
                {
                    const Demod& dm = humIn.d[b][h][0];
                    const double pr = dm.s2r * prvR[h] + dm.s2i * prvI[h], pi = dm.s2i * prvR[h] - dm.s2r * prvI[h];
                    prvR[h] = dm.s2r; prvI[h] = dm.s2i;
                    if (! gate || ! si.pres[b][h]) continue;
                    accR[h] += 0.05 * (pr - accR[h]); accI[h] += 0.05 * (pi - accI[h]);
                    const double w = std::sqrt (accR[h] * accR[h] + accI[h] * accI[h]);
                    if (w <= 0) continue;
                    dsum += w * std::atan2 (accI[h], accR[h]) / (2 * kPi * (h + 1) * hopSec);
                    wsum += w;
                }
                if (wsum > 0)
                {
                    const double resid = dsum / wsum;
                    const double nOff = std::clamp (humIn.off[b] + 0.012 * resid, -0.8, 0.8);
                    if (std::abs (nOff - humIn.off[b]) > 1e-5)
                    {
                        humIn.off[b] = nOff; humIn.tune (b);
                        humCoefsDirty = true;
                    }
                }
            }

            // notch targets and coefficients
            int found = 0, top = 0, notched = 0;
            double lvl = 0, over = 0, remain = 0;
            const int b = humBase - 1;
            const double f0 = humBase == 0 ? 0.0 : humIn.base[b] + humIn.off[b];
            for (int h = 0; h < 8; ++h)
            {
                const bool pres = humBase != 0 && si.pres[b][h];
                if (pres)
                {
                    ++found; top = h + 1;
                    lvl += 2.0 * si.C[b][h];
                    over = std::max (over, si.C[b][h] / (si.S[b][h] + 1e-30));
                }
                const bool act = humBase != 0 && h < humHarm && (mains != 0 || pres);
                hdT[h] = act ? depthT : 0.0;
                if (act && depthT > 0) ++notched;
                voicing.nOn[h] = pres;
            }
            if (humCoefsDirty && humBase != 0)
            {
                for (int h = 0; h < 8; ++h)
                {
                    const double f = (h + 1) * f0, bw = vt->humBwHz * (1.0 + 0.12 * h);
                    if (f >= 0.45 * sr) { hdT[h] = 0.0; continue; }
                    for (int c = 0; c < MaxCh; ++c)
                    {
                        const double z1 = notch[c][h].z1, z2 = notch[c][h].z2;
                        notch[c][h].setBp (sr, f, bw);
                        notch[c][h].z1 = z1; notch[c][h].z2 = z2;
                    }
                    voicing.notch[h].setBp (sr, f, bw);
                }
                humCoefsDirty = false;
            }
            View& v = an.v;
            v.humBase = humBase == 0 ? 0 : (humBase == 1 ? 50 : 60);
            v.humHz = (float) f0;
            v.humFound = found; v.humTop = top; v.humNotched = notched;
            v.humLevelDb = found ? (float) dbp (lvl) : -120.0f;
            // narrow-band ratios (3 Hz) turned into "above the noise in a 100 Hz band" (what the ear compares)
            v.humOverDb = found ? (float) std::max (0.0, 10.0 * std::log10 (over) - kHumCbDb) : 0.0f;
            // what is left: each found harmonic's excess minus the notch on it (the noise reduction takes
            // the hum and the floor down together, so it does not change how far the hum stands out)
            for (int h = 0; h < 8 && humBase != 0; ++h)
                if (si.pres[b][h])
                    remain = std::max (remain, 10.0 * std::log10 (si.C[b][h] / (si.S[b][h] + 1e-30)) - kHumCbDb - (hdT[h] > 0.0 ? depthDb : 0.0));
            v.humRemainDb = found ? (float) std::max (0.0, remain) : 0.0f;
        }

        void processFrame (long long u, long long t)
        {
            const Feat& F = feat[u & 7];
            const double* Pu = &Pring[(size_t) ((u & 3) * K)];
            const VoiceType& T = *vt;

            // HISS: decision-directed Wiener on the learned profile
            const double beta = T.nrBeta, alpha = T.nrAlpha, xiMin = 0.0031623;   // -25 dB
            const double amt = noiseFrames > 0 ? hissA * T.nrMul : 0.0;   // nothing is known about the noise yet
            for (int k = 0; k < K; ++k)
            {
                const double gamma = Pu[k] / (beta * Nz[(size_t) k] + 1e-30);
                double xi = alpha * Gp[(size_t) k] * Gp[(size_t) k] * gamP[(size_t) k] + (1.0 - alpha) * std::max (gamma - 1.0, 0.0);
                if (xi < xiMin) xi = xiMin;
                const double g = xi / (1.0 + xi);
                Gp[(size_t) k] = g; gamP[(size_t) k] = std::min (gamma, 1e6);
                red[(size_t) k] = amt > 0 ? std::min (-20.0 * std::log10 (g) * amt * airW[(size_t) k], floorDbP) : 0.0;
            }
            smoothFreq (red, red2);
            for (int k = 0; k < K; ++k)
            {
                double& s = nrRed[(size_t) k];
                const double target = red2[(size_t) k];
                s += (target - s) * (target > s ? 0.5 : 0.8);
                if (s < 1e-6) s = 0.0;
            }

            // ROOM: late reverb = the power Td ago, decayed by the measured RT, minus the noise
            const int Td = std::max (1, (int) std::lround ((roomEarly ? 0.016 : 0.05) / hopSec));
            if (roomA > 0 && u >= Td)
            {
                const double* Ph = &Phist[(size_t) (((u - Td) & 15) * K)];
                const double mu = roomEarly ? 1.2 : 1.6, cap = (roomEarly ? 9.0 : 14.0) * roomA;
                const bool strong = F.Edb > peakRecent - 6.0;
                double rtb[4], gate[4];
                for (int b = 0; b < 4; ++b)
                {
                    double rt = decIn[b].rt();
                    if (rt <= 0) rt = decInB.rt();
                    if (rt <= 0) rt = 0.2;
                    rtb[b] = rt;
                    gate[b] = std::clamp ((rt - 0.3) / 0.25, 0.0, 1.0);
                }
                for (int k = 0; k < K; ++k)
                {
                    const int b = (int) rtOfBinBand[(size_t) k];
                    double r = 0;
                    if (gate[b] > 0 && Pu[k] < 0.9 * Ph[k])
                    {
                        const double lam = std::exp (-13.8 * Td * hopSec / rtb[b]) * std::max (Ph[k] - Nz[(size_t) k], 0.0);
                        const double g = std::max (1.0 - mu * lam / (Pu[k] + 1e-30), 0.06);
                        r = std::min (-20.0 * std::log10 (g) * roomA * gate[b], cap);
                        if (strong) r = std::min (r, 3.0);
                    }
                    red[(size_t) k] = r;
                }
                smoothFreq (red, red2);
                for (int k = 0; k < K; ++k)
                {
                    double& s = roomRed[(size_t) k];
                    const double target = red2[(size_t) k];
                    s += (target - s) * (target > s ? 0.4 : 0.7);
                    if (s < 1e-6) s = 0.0;
                }
            }
            else
                for (int k = 0; k < K; ++k) { double& s = roomRed[(size_t) k]; s *= 0.3; if (s < 1e-6) s = 0.0; }

            // BREATH (whole frame), never while voiced speech is near
            bool voicedAhead = false;
            for (long long i = u + 1; i <= t; ++i) voicedAhead |= feat[i & 7].voiced;
            const bool cand = F.breathCand && ! voicedAhead;
            double bT = cand ? breathA : 0.0;
            if (natural && cand) bT = std::min (bT, std::max (0.0, F.Edb - (sl - 36.0)));
            if (bT > bgr) bgr = std::min (bT, bgr + (natural ? 2.0 : 3.0));
            else bgr = std::max (bT, bgr - (voicedAhead ? 6.0 : 1.5));   // speech coming: let go at once
            if (bgr < 1e-6) bgr = 0.0;

            // TEETH: de-ess and de-plosive, attack from the look-ahead
            double xs = -99, xp = -99;
            for (long long i = std::max (0LL, u - 1); i <= t; ++i) { xs = std::max (xs, feat[i & 7].essX); xp = std::max (xp, feat[i & 7].plosX); }
            const double eT = std::min (18.0, essA * std::max (0.0, xs));
            egr = eT >= egr ? eT : std::max (eT, egr - 1.5);
            if (egr < 1e-6) egr = 0.0;
            const double pT = xp > 0 ? std::min (30.0, plosA * (xp + 8.0)) : 0.0;
            pgr = pT >= pgr ? pT : std::max (pT, pgr - 1.0);
            if (pgr < 1e-6) pgr = 0.0;

            // total gain, applied to every pair (real, symmetric: the pair stays separable)
            double eOut = 0, eFl = 0, eRt = 0, nRt = 0, nrSum = 0, roomSum = 0; int nrN = 0;
            const int b200 = std::clamp ((int) std::lround (200.0 * N / sr), 0, K - 1), b8k = std::clamp ((int) std::lround (8000.0 * N / sr), 0, K - 1);
            for (int k = 0; k < K; ++k)
            {
                const double tot = std::min (60.0, nrRed[(size_t) k] + roomRed[(size_t) k] + bgr + egr * wEss[(size_t) k] + pgr * wPlos[(size_t) k]);
                const double g = tot > 0.0 ? std::pow (10.0, -tot / 20.0) : 1.0;
                G[(size_t) k] = g;
                if (k >= bE0 && k <= bE1) eOut += Pu[k] * g * g;
                if (k >= bF0 && k <= bE1) eFl += Pu[k] * g * g;
                if (k >= bRt0 && k <= bRt1) { eRt += Pu[k] * g * g; nRt += Nz[(size_t) k] * g * g; }
                if (k >= b200 && k <= b8k) { nrSum += nrRed[(size_t) k]; roomSum += roomRed[(size_t) k]; ++nrN; }
            }
            eOut *= cN;
            for (int p = 0; p < nPairs; ++p)
            {
                const double* sre = &specRe[(size_t) (((u & 3) * 4 + p) * N)];
                const double* sim = &specIm[(size_t) (((u & 3) * 4 + p) * N)];
                double* re = tmpRe.data(); double* im = tmpIm.data();
                for (int k = 0; k < N; ++k)
                {
                    const double g = G[(size_t) (k <= N / 2 ? k : N - k)];
                    re[k] = sre[k] * g; im[k] = sim[k] * g;
                }
                fft.run (re, im, true);
                const double sc = 0.5 / N;
                const int ca = 2 * p, cb = 2 * p + 1;
                for (int n = 0; n < N; ++n)
                {
                    const double w = win[(size_t) n] * sc;
                    ola[ca][(size_t) n] += re[n] * w;
                    if (cb < nch) ola[cb][(size_t) n] += im[n] * w;
                }
            }
            std::copy (Pu, Pu + K, &Phist[(size_t) ((u & 15) * K)]);

            // LEVEL: slow evener on voiced frames (frozen in pauses)
            const double eoDb = dbp (eOut);
            if (F.voiced)
            {
                if (! evInit) { Ls = Lt = eoDb; evInit = true; evFrames = 0; }
                // both averages start as a plain mean of what was said so far: the quiet edge of the first word must not set the level
                const double first = 1.0 / (double) ++evFrames;
                Ls += std::max (first, 1.0 - std::exp (-hopSec / 0.4)) * (eoDb - Ls);
                Lt += std::max (first, 1.0 - std::exp (-hopSec / 6.0)) * (Ls - Lt);
                evTarget = evenT * std::clamp (Lt - Ls, -9.0, 9.0);
            }
            if (evenT <= 0.0) evTarget = 0.0;
            evGainDb += (1.0 - std::exp (-hopSec / 0.25)) * (evTarget - evGainDb);
            if (std::abs (evGainDb - evTarget) < 1e-4 && evTarget == 0.0) evGainDb = 0.0;
            evPrevLin = evLin;
            evLin = evGainDb == 0.0 ? 1.0 : std::pow (10.0, evGainDb / 20.0);

            // ANALYSIS of frame u
            analyseFrame (F, eoDb, cN * eFl, cN * eRt, cN * nRt);
            View& v = an.v;
            v.meter[mHum] = (float) (v.humNotched > 0 ? depthDb : 0.0);
            v.meter[mHiss] = nrN ? (float) (nrSum / nrN) : 0.0f;
            v.meter[mBreath] = (float) bgr;
            v.meter[mEss] = (float) egr;
            v.meter[mPlosive] = (float) pgr;
            v.meter[mRoom] = nrN ? (float) (roomSum / nrN) : 0.0f;
            v.meter[mEven] = (float) evGainDb;
            v.meter[mLimit] = (float) (-20.0 * std::log10 (std::max (gL, 1e-6)));
            repairsRecent *= std::exp (-hopSec / 1.0);
            v.meter[mClicks] = (float) repairsRecent;
        }

        void analyseFrame (const Feat& F, double eoDb, double eFl, double eRt, double nRt)
        {
            View& v = an.v;
            const double gdb = 20.0 * std::log10 (std::max (1e-9, go * evLin));
            const double outDb = eoDb + gdb;
            // the hiss floor (300 Hz..10 kHz, so hum is judged on its own), averaged in dB over frames that
            // are only noise (within 1.5 dB of the learned floor: no breath edge or click tail)
            if (F.E < F.floorE * 1.4 && noiseFrames > 10 && ! F.gap)
            {
                const double d = dbp (eFl) + gdb;
                floorOutDb = floorOutDb < -119.0 ? d : floorOutDb + 0.05 * (d - floorOutDb);
            }
            if (noiseFrames > 0) decOut.push (dbp (eRt), dbp (nRt), hopSec);

            // harsh S
            {
                const double x = F.essX, res = x - egr;
                if (x > 0)
                {
                    if (! sOn) { sOn = true; sLen = 0; sMaxX = -99; sMaxRes = -99; }
                    ++sLen; sGap = 0; sMaxX = std::max (sMaxX, x); sMaxRes = std::max (sMaxRes, res);
                }
                else if (sOn && ++sGap >= 3)
                {
                    if (sLen >= 4 && sMaxX >= 2.0) an.addEvent (kHarshS, sMaxRes > 3.0, (float) sMaxX);
                    sOn = false;
                }
            }
            // plosives
            {
                const double x = F.plosX, res = x - pgr;
                if (x > 0)
                {
                    if (! pOn) { pOn = true; pLen = 0; pMaxX = -99; pMaxRes = -99; }
                    ++pLen; pGap = 0; pMaxX = std::max (pMaxX, x); pMaxRes = std::max (pMaxRes, res);
                }
                else if (pOn && ++pGap >= 4)
                {
                    if (pLen >= 2) an.addEvent (kPlosives, pMaxRes > 2.0, (float) pMaxX);
                    pOn = false;
                }
            }
            // breaths
            {
                if (F.breathCand)
                {
                    if (! bOn) { bOn = true; bLen = 0; bE = -120.0; bEo = -120.0; bGap = 0; }
                    ++bLen; bGap = 0;
                    if (F.Edb > bE) { bE = F.Edb; bEo = F.Edb - bgr; }   // judged at its loudest frame
                }
                else if (bOn && ++bGap > 2)
                {
                    if (bLen >= breathMinFrames)
                    {
                        const double inRel = bE - sl, outRel = bEo - sl;
                        an.addEvent (kBreaths, outRel > VerdictRules::breathLoudRelDb, (float) inRel);
                    }
                    bOn = false;
                }
            }

            v.floorInDb = (float) dbp (bandE (Nz.data(), bF0, bE1));
            v.floorOutDb = (float) floorOutDb;
            v.speechDb = slValid ? (float) sl : -120.0f;
            const double rtI = decInB.rt();
            v.rtIn = (float) rtI; v.rtOut = (float) decOut.rt(); v.rtSegments = decInB.segs;
            for (int k = 0; k < kNumKinds; ++k) v.heard[k].value = (float) v.heard[k].recent;
            v.heard[kHum].count = v.humFound; v.heard[kHum].value = v.humHz;
            v.heard[kHiss].value = v.floorInDb;
            v.heard[kRoom].value = v.rtIn;
            for (int k = 0; k < kNumKinds; ++k) v.heard[k].found = foundRaw (v, k);

            uint16_t marks = 0;
            if (v.heard[kHum].found) { marks |= 1u << kHum; if (v.humRemainDb > VerdictRules::humOnDb) marks |= 1u << (8 + kHum); }
            if (v.heard[kHiss].found && F.quiet) { marks |= 1u << kHiss; if (v.floorOutDb > VerdictRules::floorOnDb) marks |= 1u << (8 + kHiss); }
            if (v.heard[kRoom].found && ! F.active && sinceActive < (int) (0.5 / hopSec)) { marks |= 1u << kRoom; if (v.rtOut > VerdictRules::rtOn) marks |= 1u << (8 + kRoom); }
            an.column ((float) F.Edb, (float) outDb, (float) F.floorDb, marks);
            an.tick();
        }

        // smoothing over frequency, wider at the top (about constant in ERB)
        void smoothFreq (const std::vector<double>& in, std::vector<double>& out)
        {
            double acc = 0;
            for (int k = 0; k < K; ++k) { acc += in[(size_t) k]; pre[(size_t) k] = acc; }
            for (int k = 0; k < K; ++k)
            {
                const int w = 1 + k / 48;
                const int a = std::max (0, k - w), b = std::min (K - 1, k + w);
                const double s = pre[(size_t) b] - (a > 0 ? pre[(size_t) a - 1] : 0.0);
                out[(size_t) k] = s / (b - a + 1);
            }
        }

        //======================================================================
        static constexpr double kNoiseBias = 1.3;    // tracker -> mean noise power (fitted offline on white and pink noise: within 0.1 dB)
        static constexpr double kMinStatBias = 4.0;  // 1.5 s minimum of the smoothed power (4.6 dB under the mean) x 4: a bound 1.4 dB over the mean
        static constexpr double kMinToMean = 2.9;     // ... and back: the mean is 4.6 dB over that minimum
        static constexpr double kSilenceE = 1e-11;    // -110 dBFS: digital silence, not a room
        static constexpr int kMsSubs = 8;
        int msSubFrames = 35, msCount = 0, msSlot = 0;
        static constexpr double kClickAbs = 5e-4;    // -66 dBFS: nothing quieter is a click
        static constexpr double kPulseRatio = 2.0;   // a click is more than twice any peak one pitch period before it
        static constexpr double kClickPeakK = 0.22;  // x clickK: how far over the recent peaks (2.2 x for clickK 10)
        int arCtx = 480;                             // AR context: 10 ms
        std::vector<double> arBuf, arF, arB, arE, arFill, arRhs, arBand;
        Bq lpA, lpB;
        static constexpr double kHumCbDb = 15.2;     // 10 log10 (100 Hz / 3 Hz)

        double sr = 48000.0, hopSec = 256.0 / 48000.0, cN = 1.0;
        int N = 1024, H = 256, K = 513, LAc = 144, LAl = 96, ND = 1536, latency = 1776;
        int clkMaxLen = 96, clkPre = 14, clkPost = 12;
        Fft fft;
        std::vector<double> win;
        int rawMask = 0, clkMask = 0, dryMask = 0, limMask = 0;
        std::vector<double> raw[MaxCh], clk[MaxCh], dry[MaxCh], inBuf[MaxCh], ola[MaxCh], outHop[MaxCh], lim[MaxCh];
        std::vector<double> specRe, specIm, tmpRe, tmpIm, Pring, Phist;
        std::vector<double> Sm, Sm2, msMin, Nz, Gp, gamP, nrRed, roomRed, red, red2, pre, G, airW, wEss, wPlos, rtOfBinBand;
        std::vector<double> dqV, mHist;
        std::vector<long long> dqI;
        int dqH = 0, dqT = 0, mPos = 0, redCount = 0;
        double redSum = 0.0, gL = 1.0, limRel = 0.0004;

        long long now = 0, frameCount = 0, noiseFrames = 0;
        // learning at the start and after a gap (learnNoise)
        std::vector<double> wSm, wMin, stSum;
        long long wCount = 0, stRun = 0, soundRun = 0, cutRun = 0;
        double stE = 0.0, lostE = 0.0;
        bool afterGap = false;
        int inPos = 0, hopPos = 0;
        int nch = 2, nPairs = 1;
        sk::Layout lay;
        sk::OutMode outMode = sk::OutMode::stereo;

        // parameters
        float last[kNumParams];
        double depthT = 0, depthDb = 0, hissT = 0, floorDbP = 15, keepAir = 0.3, breathDbP = 0, clickAmt = 0, essT = 0, plosT = 0, roomT = 0, evenT = 0;
        double ceilLin = 1.0, outT = 1.0;
        int mains = 0, humHarm = 8, voiceType = 0;
        bool natural = true, roomEarly = false, listen = false, bandsReady = false;
        const VoiceType* vt = &kVoiceTypes[0];
        int bE0 = 0, bE1 = 0, bF0 = 0, bLf0 = 0, bLf1 = 0, bMid0 = 0, bMid1 = 0, bEss0 = 0, bEss1 = 0, bBr0 = 0, bBr1 = 0, bHf0 = 0, bHf1 = 0, bRt0 = 0, bRt1 = 0;
        int bandLo[4] = {}, bandHi[4] = {};

        // smoothing state
        double hissA = 0, breathA = 0, essA = 0, plosA = 0, roomA = 0;
        double wS = 0, wST = 0, wL = 0, go = 1.0;
        double rampStep = 1.0 / 960.0;          // 20 ms (per sample)
        double goC = 0.002;
        double bgr = 0, egr = 0, pgr = 0;
        double evGainDb = 0, evTarget = 0, evLin = 1.0, evPrevLin = 1.0, Ls = -120, Lt = -120;
        bool evInit = false;
        long long evFrames = 0;

        // hum
        HumMeter humIn;
        HumStats hsIn[1];
        int humBase = 0;            // 0 none, 1 = 50 Hz, 2 = 60 Hz
        long long gateFrames = 0;
        double accR[8] = {}, accI[8] = {}, prvR[8] = {}, prvI[8] = {};
        Bq notch[MaxCh][8];
        double hd[8] = {}, hdT[8] = {};
        double hdC = 0.0003;        // about 70 ms
        bool humCoefsDirty = true;

        // detectors
        Voicing voicing;
        Feat feat[8];
        double sl = -120.0, peakRecent = -120.0, lfAvgDb = -120.0, floorOutDb = -120.0, floorOutP = 0.0;
        bool slValid = false;
        int sinceVoiced = 1000, sinceActive = 1000, sinceVoicedMin = 15, breathMinFrames = 22, presOnFrames = 94, presOffFrames = 188, humGateFrames = 38;
        Decay decIn[4], decInB, decOut;

        // clicks
        Bq chp1, chp2;
        int cState = 0, cBelow = 0, cCool = 0;
        long long cStart = 0;
        std::vector<double> hpHist, lfHist;
        Bq clf1, clf2;
        int hpMask = 1023, pulseMin = 120, pulseMax = 600;
        long long cPeakAt = 0;
        double cM = 1e-10, cMF = 0, cPeak = 0, cMc = 0.004, repairsRecent = 0, cPk = 0, cPkF = 0, cPkDecay = 0.999;
        Rep rep[8];
        int nRep = 0;

        // events
        bool sOn = false, pOn = false, bOn = false;
        int sLen = 0, sGap = 0, pLen = 0, pGap = 0, bLen = 0, bGap = 0;
        double sMaxX = 0, sMaxRes = 0, pMaxX = 0, pMaxRes = 0, bE = 0, bEo = 0;

        Analysis an;
    };

    //==========================================================================
    // Offline render of a whole take (the Render Clean chip): a first pass learns the noise,
    // the hum, the speech level and the room; a second pass renders from that state, so the
    // start of the take is as clean as the rest. The latency is removed: out has the same
    // length as in. removed = true renders what was taken away instead.
    // in / out: channels x samples (1, 2, 6 or 8 channels; kit order for surround).
    inline bool renderTake (const float* params, const std::vector<std::vector<float>>& in, double sampleRate, bool removed,
                            std::vector<std::vector<float>>& out, const std::atomic<bool>* cancel = nullptr)
    {
        const int nc = (int) in.size();
        if (nc < 1 || nc > MaxCh) return false;
        const int nIn = nc <= 2 ? nc : (nc <= 6 ? 6 : 8);   // 3 to 5 and 7 channels run with the missing ones silent
        const long long n = (long long) in[0].size();
        auto d = std::make_unique<Dsp>();
        d->prepare (sampleRate);
        float p[kNumParams];
        for (int i = 0; i < kNumParams; ++i) p[i] = params[i];
        p[pListen] = removed ? 1.0f : 0.0f;
        d->setParams (p);
        d->setOutput (nIn >= 8 ? sk::OutMode::surround71 : (nIn >= 6 ? sk::OutMode::surround51 : sk::OutMode::stereo), 0.0);
        double x[MaxCh], o[sk::MaxOut];
        // the noise the second pass starts from: the median of what the first pass knew over 10 s from its first look,
        // so a take that ends in a fade or in silence does not hand its end to its start
        std::vector<std::vector<double>> looks;
        const long long every = (long long) (0.25 * sampleRate);
        for (long long i = 0; i < n; ++i)
        {
            if (i % every == 0 && looks.size() < 40) if (const auto* np = d->noiseProfile()) looks.push_back (*np);
            for (int c = 0; c < MaxCh; ++c) x[c] = c < nc ? (double) in[(size_t) c][(size_t) i] : 0.0;
            d->processMulti (x, nIn, o);
            if (cancel != nullptr && (i & 65535) == 0 && cancel->load()) return false;
        }
        d->restartKeepLearning();
        if (! looks.empty())
        {
            std::vector<double> mid (looks[0].size()), v (looks.size());
            for (size_t k = 0; k < mid.size(); ++k)
            {
                for (size_t j = 0; j < looks.size(); ++j) v[j] = looks[j][k];
                std::nth_element (v.begin(), v.begin() + (long) (v.size() / 2), v.end());
                mid[k] = v[v.size() / 2];
            }
            d->setNoiseProfile (mid);
        }
        const int lat = d->getLatencySamples();
        out.assign ((size_t) nc, std::vector<float> ((size_t) n, 0.0f));
        for (long long i = 0; i < n + lat; ++i)
        {
            for (int c = 0; c < MaxCh; ++c) x[c] = (c < nc && i < n) ? (double) in[(size_t) c][(size_t) i] : 0.0;
            d->processMulti (x, nIn, o);
            const long long j = i - lat;
            if (j >= 0) for (int c = 0; c < nc; ++c) out[(size_t) c][(size_t) j] = (float) o[nc == 1 ? 0 : c];
            if (cancel != nullptr && (i & 65535) == 0 && cancel->load()) return false;
        }
        return true;
    }
}
