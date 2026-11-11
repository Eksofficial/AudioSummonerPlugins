#pragma once

// Sieve DSP: an automatic cleaner that splits the sound into many bands and only
// moves what stands out.
//
//   Engine - a 75%-overlap STFT (2048 samples at 44.1/48 kHz, 4096 and 8192 above),
//            real gains per bin and no phase change, so it cannot phase or comb;
//            with every control at zero it is the input, delayed (bit-exact up to
//            rounding). Stereo is handled as mid / side, with the same gain on
//            both so the image does not move.
//   Mud    - 24 bands, each read as its spectral envelope (the loudest bins, over at
//            least 200 Hz, so a sparse harmonic series reads as a smooth line).
//            Each band is compared with the 40th percentile of its neighbours
//            (1.5 octaves either side, the nearest ones left out), so a hump is
//            found without any fixed EQ curve. Humps are turned down in time with
//            their own level (about 0.15 s to see, 40 ms to cut, 0.25 s to let go).
//   Harsh  - the same idea per bin: a bin that rises above the local average
//            (a sixth of an octave either side) is turned down for as long as it
//            sticks out. This is the narrow, fast part (resonances, sibilance).
//   Punch  - per band, a rise over the slow average of that band is lifted and a
//            fall eased, which sharpens attacks and shortens tails.
//   Space  - Mono Below folds the side signal under a corner; Narrow takes the
//            side out of the muddy low-mids in proportion to how muddy they are.
//   Presence - a 1-4 kHz lift scaled by how much was cleaned.
//   Heat   - what was removed (the "debris") is band-limited, saturated and added
//            back, so pushing the cleanup past the point where cutting would turn
//            dull makes it thicker and more aggressive instead.
//   Match  - output loudness follows the input's (A-weighted energy, 0.4 s).
//   Hear Removed - plays only the debris.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkDelta.h"
#include "SieveParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace siv
{
    //==========================================================================
    // Radix-2 complex FFT, in place.
    struct Fft
    {
        int n = 0;
        std::vector<double> cs, sn;
        std::vector<int> rev;

        void init (int size)
        {
            n = size;
            cs.resize ((size_t) n / 2); sn.resize ((size_t) n / 2); rev.resize ((size_t) n);
            for (int i = 0; i < n / 2; ++i) { cs[(size_t) i] = std::cos (sk::twoPi * i / n); sn[(size_t) i] = -std::sin (sk::twoPi * i / n); }
            int bits = 0;
            while ((1 << bits) < n) ++bits;
            for (int i = 0; i < n; ++i)
            {
                int r = 0;
                for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
                rev[(size_t) i] = r;
            }
        }

        void run (double* re, double* im, bool inverse) const
        {
            for (int i = 0; i < n; ++i)
            {
                const int j = rev[(size_t) i];
                if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
            }
            for (int len = 2; len <= n; len <<= 1)
            {
                const int half = len >> 1, step = n / len;
                for (int i = 0; i < n; i += len)
                    for (int k = 0; k < half; ++k)
                    {
                        const double wr = cs[(size_t) (k * step)], wi = inverse ? -sn[(size_t) (k * step)] : sn[(size_t) (k * step)];
                        const int a = i + k, b = a + half;
                        const double tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
                        re[b] = re[a] - tr; im[b] = im[a] - ti;
                        re[a] += tr; im[a] += ti;
                    }
            }
            if (inverse) { const double s = 1.0 / n; for (int i = 0; i < n; ++i) { re[i] *= s; im[i] *= s; } }
        }
    };

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int NB = 24;

        struct View
        {
            float gain[NB] {};    // dB moved in each band (cut negative)
            float level[NB] {};   // 0..1 relative level of each band
            float cleaned = 0, makeup = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            N = sr <= 56000.0 ? 2048 : (sr <= 112000.0 ? 4096 : 8192);
            hop = N / 4; K = N / 2 + 1;
            fft.init (N);
            win.resize ((size_t) N);
            for (int n = 0; n < N; ++n) win[(size_t) n] = std::sin (sk::pi * (n + 0.5) / N);
            for (auto* v : { &inL, &inR, &accL, &accR, &accDL, &accDR }) v->assign ((size_t) N, 0.0);
            for (auto* v : { &zr, &zi, &yr, &yi }) v->assign ((size_t) N, 0.0);
            for (auto* v : { &lr, &li, &rr, &ri, &mr, &mi, &sr_, &si, &pw, &psm, &dbk, &prefix, &resG, &lin, &sgain, &mudI, &gdb, &gtmp, &wLoud, &presShape, &depthRes, &monoFade, &region, &pLong, &lg2 })
                v->assign ((size_t) K + 2, 0.0);
            hopS = (double) hop / sr;
            limiter.prepare (sr);
            delta.prepare (sr);
            buildTables();
            for (int c = 0; c < 2; ++c)   // two channels, 4th order each: 150 Hz to 7 kHz
            {
                bpHp[(size_t) (2 * c)].highpass (sr, 150.0, 0.5412); bpHp[(size_t) (2 * c + 1)].highpass (sr, 150.0, 1.3066);
                bpLp[(size_t) (2 * c)].lowpass (sr, 7000.0, 0.5412); bpLp[(size_t) (2 * c + 1)].lowpass (sr, 7000.0, 1.3066);
            }
            smoothF = sk::timeCoef (0.020, sr);
            dirty = true; primed = false;
            reset();
        }

        void reset()
        {
            for (auto* v : { &inL, &inR, &accL, &accR, &accDL, &accDR }) std::fill (v->begin(), v->end(), 0.0);
            pos = 0; cnt = 0;
            std::fill (psm.begin(), psm.end(), 0.0); std::fill (resG.begin(), resG.end(), 0.0); std::fill (pLong.begin(), pLong.end(), 0.0);
            ls.fill (0.0); slowE.fill (0.0); mudG.fill (0.0); punchG.fill (0.0); tonal.fill (1.0);
            first = true; cleanedness = 0.0; mlDb = 0.0; makeDb = 0.0;
            for (auto& b : bpHp) b.reset();
            for (auto& b : bpLp) b.reset();
            heatEnv[0] = heatEnv[1] = 1.0e-4;
            limiter.reset();
            delta.reset();
            cMain = tListen > 0.5 ? 0.0 : 1.0; cListen = 1.0 - cMain; cOut = tOut;
            aClean = tClean; aPunch = tPunch; aPres = tPres; aHeat = tHeat; aNarrow = tNarrow;
        }

        int getLatencySamples() const { return N - 1 + limiter.latency(); }

        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) {}

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            tClean = v[pClean] / 100.0; tPunch = v[pPunch] / 100.0; tPres = v[pPresence] / 100.0; tHeat = v[pHeat] / 100.0;
            tNarrow = v[pNarrow] / 100.0;
            maxCut = v[pMaxCut];
            sens = v[pSens] / 100.0;
            const double sp = v[pSpeed] / 100.0, scale = 2.0 - 1.5 * sp;   // slow 2.0 ... fast 0.5
            cLs = std::exp (-hopS / (0.150 * scale));
            cSlow = std::exp (-hopS / (0.140 * scale));
            cMudA = std::exp (-hopS / (0.040 * scale));
            cMudR = std::exp (-hopS / (0.250 * scale));
            cPunchR = std::exp (-hopS / (0.060 * scale));
            cResR = std::exp (-hopS / (0.070 * scale));
            cParam = std::exp (-hopS / 0.050);
            cMatch = std::exp (-hopS / 0.400);
            matchOn = v[pMatch] > 0.5f;
            delta.set (v[pDelta] > 0.5f);
            tListen = v[pListen] > 0.5f && v[pDelta] < 0.5f ? 1.0 : 0.0;   // (Delta Solo already shows the change)
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            const double mb = v[pMonoBelow];
            for (int k = 0; k < K; ++k)
            {
                const double f = k * sr / N;
                monoFade[(size_t) k] = mb <= 0.5 ? 1.0 : sk::clampd ((f - 0.6 * mb) / (0.8 * mb), 0.0, 1.0);
                monoFade[(size_t) k] = monoFade[(size_t) k] * monoFade[(size_t) k] * (3.0 - 2.0 * monoFade[(size_t) k]);
            }
            if (! primed)
            {
                aClean = tClean; aPunch = tPunch; aPres = tPres; aHeat = tHeat; aNarrow = tNarrow;
                cMain = tListen > 0.5 ? 0.0 : 1.0; cListen = 1.0 - cMain; cOut = tOut;
                primed = true;
            }
            dirty = false;
        }

        //======================================================================
        inline void process (double inLs, double inRs, double* out)
        {
            inL[(size_t) pos] = inLs; inR[(size_t) pos] = inRs;
            if (++pos >= N) pos = 0;
            if (++cnt >= N) cnt = 0;
            if (cnt % hop == 0) frame();

            double yl = accL[(size_t) cnt], yr = accR[(size_t) cnt];
            double dl = accDL[(size_t) cnt], dr = accDR[(size_t) cnt];
            accL[(size_t) cnt] = accR[(size_t) cnt] = accDL[(size_t) cnt] = accDR[(size_t) cnt] = 0.0;

            // Heat: the debris, band-limited and saturated to its own level, added back
            double hl = 0.0, hr = 0.0;
            if (aHeat > 1.0e-3)   // (also while Hear Removed fades in or out: gating it at the halfway point clicked)
            {
                hl = heatSat (bpLp[1].process (bpLp[0].process (bpHp[1].process (bpHp[0].process (dl)))), 0);
                hr = heatSat (bpLp[3].process (bpLp[2].process (bpHp[3].process (bpHp[2].process (dr)))), 1);
            }
            cMain += ((1.0 - tListen) - cMain) * (1.0 - smoothF);
            cListen += (tListen - cListen) * (1.0 - smoothF);
            cOut += (tOut - cOut) * (1.0 - smoothF);
            double io[2] = { (cMain * (yl + 1.6 * aHeat * hl) + cListen * dl) * cOut,
                             (cMain * (yr + 1.6 * aHeat * hr) + cListen * dr) * cOut };
            limiter.process (io, 2);
            delta.process (inLs, inRs, getLatencySamples(), cOut, io[0], io[1]);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
        }

        void fillView (View& vw) const
        {
            double mx = -200.0;
            for (int b = 0; b < NB; ++b) mx = std::max (mx, ls[(size_t) b]);
            for (int b = 0; b < NB; ++b)
            {
                vw.gain[b] = (float) (mudG[(size_t) b] + punchG[(size_t) b]);
                vw.level[b] = (float) sk::clampd ((ls[(size_t) b] - mx + 60.0) / 60.0, 0.0, 1.0);
            }
            vw.cleaned = (float) cleanedness;
            vw.makeup = (float) makeDb;
        }

    private:
        static inline double dbOf (double x) { return 4.342944819 * std::log (x); }

        // Bands, per-bin tables
        void buildTables()
        {
            static const double edges[NB + 1] = { 20, 50, 80, 120, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 13000, 20000 };
            auto binOf = [this] (double f) { return (int) sk::clampd (std::round (f * N / sr), 1.0, (double) (K - 1)); };
            kMin = binOf (20.0);
            for (int b = 0; b < NB; ++b)
            {
                bandLo[(size_t) b] = binOf (edges[b]);
                bandHi[(size_t) b] = std::max (bandLo[(size_t) b] + 1, std::min (K, binOf (edges[b + 1])));
                if (b + 1 == NB) bandHi[(size_t) b] = std::min (K, std::max (bandLo[(size_t) b] + 1, binOf (std::min (edges[b + 1], 0.46 * sr))));
                const double fc = std::sqrt (edges[b] * edges[b + 1]);
                centre[(size_t) b] = std::log2 (fc);
                wMud[(size_t) b] = fc < 50.0 ? 0.0 : fc < 120.0 ? 0.4 : fc < 250.0 ? 0.6 : fc < 500.0 ? 0.9 : fc < 2000.0 ? 0.5 : fc < 6000.0 ? 0.6 : 0.35;
                wPunch[(size_t) b] = fc < 60.0 ? 0.0 : fc < 100.0 ? 0.6 : fc < 8000.0 ? 1.0 : 0.8;
                // the mud detector's window: the band, widened to at least 200 Hz (wider than the spacing of a voice's harmonics)
                const int ext = std::max (0, (int) std::ceil ((200.0 * N / sr - (bandHi[(size_t) b] - bandLo[(size_t) b])) * 0.5));
                envLo[(size_t) b] = std::max (1, bandLo[(size_t) b] - ext);
                envHi[(size_t) b] = std::max (envLo[(size_t) b] + 1, std::min (K - 1, bandHi[(size_t) b] + ext));
            }
            for (int k = 0; k < K; ++k)
            {
                const double f = std::max (k, 1) * sr / N, lf = std::log2 (f);
                int b0 = 0, b1 = 0; double fr = 0.0;
                if (lf >= centre[NB - 1]) b0 = b1 = NB - 1;
                else if (lf > centre[0])
                {
                    while (b0 + 1 < NB && centre[(size_t) (b0 + 1)] <= lf) ++b0;
                    b1 = std::min (NB - 1, b0 + 1);
                    fr = (lf - centre[(size_t) b0]) / std::max (1.0e-9, centre[(size_t) b1] - centre[(size_t) b0]);
                }
                ib0[(size_t) k] = b0; ib1[(size_t) k] = b1; ifr[(size_t) k] = fr;
                lg2[(size_t) k] = std::log2 ((k + 0.5) * sr / N / 1000.0);

                // A-weighting (power) so the loudness match looks at what the ear does
                const double f2 = f * f, a = 12194.0 * 12194.0 * f2 * f2 / ((f2 + 20.6 * 20.6) * std::sqrt ((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
                wLoud[(size_t) k] = a * a;
                const double x = (lf - std::log2 (2500.0)) / 0.9;
                presShape[(size_t) k] = std::exp (-0.5 * x * x);
                depthRes[(size_t) k] = f < 500.0 ? 0.25 : f < 2000.0 ? 0.25 + 0.55 * (f - 500.0) / 1500.0 : f < 6000.0 ? 1.0 : f < 12000.0 ? 0.9 : 0.5;
                const double rl = (f - 130.0) / 70.0, rh = (700.0 - f) / 200.0;
                region[(size_t) k] = sk::clampd (std::min (rl, rh), 0.0, 1.0);
            }
            kRes0 = binOf (200.0);
            kRes1 = std::min (K - 1, binOf(std::min (16000.0, 0.45 * sr)));
        }

        // A straight line in dB over log-frequency through the band levels lv: the median of the pairwise slopes and the
        // median intercept, over the bands that are not empty (within 45 dB of the loudest)
        void fitTilt (const std::array<double, NB>& lv, double& slope, double& icpt) const
        {
            double mx = -400.0;
            for (int b = 0; b < NB; ++b) mx = std::max (mx, lv[(size_t) b]);
            std::array<double, 256> sl {}; std::array<double, NB> ys {}; std::array<int, NB> idx {};
            int nsl = 0, nfit = 0;
            for (int b = 2; b <= 22; ++b)
                if (lv[(size_t) b] >= mx - 45.0) idx[(size_t) nfit++] = b;   // (empty bands above a low-passed source would tilt the fit)
            for (int i = 0; i < nfit; ++i)
                for (int j = i + 1; j < nfit; ++j)
                    sl[(size_t) nsl++] = (lv[(size_t) idx[(size_t) j]] - lv[(size_t) idx[(size_t) i]]) / (centre[(size_t) idx[(size_t) j]] - centre[(size_t) idx[(size_t) i]]);
            slope = 0.0; icpt = 0.0;
            if (nfit < 6) return;
            std::nth_element (sl.begin(), sl.begin() + nsl / 2, sl.begin() + nsl);
            slope = sl[(size_t) (nsl / 2)];
            for (int i = 0; i < nfit; ++i) ys[(size_t) i] = lv[(size_t) idx[(size_t) i]] - slope * centre[(size_t) idx[(size_t) i]];
            std::nth_element (ys.begin(), ys.begin() + nfit / 2, ys.begin() + nfit);
            icpt = ys[(size_t) (nfit / 2)];
        }

        double heatSat (double x, int ch)
        {
            const double ax = std::abs (x);
            double& e = heatEnv[ch];
            e = ax > e ? 0.9 * e + 0.1 * ax : 0.9995 * e + 0.0005 * ax;
            const double ee = std::max (e, 1.0e-7);
            return ee * std::tanh (3.0 * x / ee) * (1.0 / std::tanh (3.0));
        }

        //======================================================================
        // One hop of the STFT.
        void frame()
        {
            const bool wantDebris = aHeat > 1.0e-3 || tListen > 0.5 || cListen > 1.0e-3;

            for (int n = 0; n < N; ++n)
            {
                const int idx = (pos + n) % N;
                zr[(size_t) n] = inL[(size_t) idx] * win[(size_t) n];
                zi[(size_t) n] = inR[(size_t) idx] * win[(size_t) n];
            }
            fft.run (zr.data(), zi.data(), false);

            double Ein = 0.0;
            for (int k = 0; k < K; ++k)
            {
                const int nk = (N - k) % N;
                const double ar = zr[(size_t) k], ai = zi[(size_t) k], br = zr[(size_t) nk], bi = -zi[(size_t) nk];
                lr[(size_t) k] = 0.5 * (ar + br); li[(size_t) k] = 0.5 * (ai + bi);
                rr[(size_t) k] = 0.5 * (ai - bi); ri[(size_t) k] = -0.5 * (ar - br);
                mr[(size_t) k] = 0.5 * (lr[(size_t) k] + rr[(size_t) k]); mi[(size_t) k] = 0.5 * (li[(size_t) k] + ri[(size_t) k]);
                sr_[(size_t) k] = 0.5 * (lr[(size_t) k] - rr[(size_t) k]); si[(size_t) k] = 0.5 * (li[(size_t) k] - ri[(size_t) k]);
                pw[(size_t) k] = 0.5 * (lr[(size_t) k] * lr[(size_t) k] + li[(size_t) k] * li[(size_t) k] + rr[(size_t) k] * rr[(size_t) k] + ri[(size_t) k] * ri[(size_t) k]);
                if (k >= kMin) Ein += wLoud[(size_t) k] * pw[(size_t) k];
            }

            // controls glide from hop to hop
            const double pc = 1.0 - cParam;
            aClean += (tClean - aClean) * pc; aPunch += (tPunch - aPunch) * pc; aPres += (tPres - aPres) * pc;
            aHeat += (tHeat - aHeat) * pc; aNarrow += (tNarrow - aNarrow) * pc;

            const bool active = Ein > 1.0e-12 * N;
            analyse (active);

            // gains per bin (dB), smoothed across frequency, then linear
            for (int k = 0; k < K; ++k)
            {
                double g = 0.0;
                if (k >= kMin)
                {
                    const double f = ifr[(size_t) k];
                    const int b0 = ib0[(size_t) k], b1 = ib1[(size_t) k];
                    mudI[(size_t) k] = mudG[(size_t) b0] * (1.0 - f) + mudG[(size_t) b1] * f;
                    const double pI = punchG[(size_t) b0] * (1.0 - f) + punchG[(size_t) b1] * f;
                    g = mudI[(size_t) k] + pI + resG[(size_t) k] + aPres * 3.0 * presShape[(size_t) k] * (0.5 + 0.5 * cleanedness);
                    g = sk::clampd (g, -(maxCut + 4.0), 7.0);
                }
                else mudI[(size_t) k] = 0.0;
                gdb[(size_t) k] = g;
            }
            for (int k = 0; k < K; ++k)
            {
                const double a = gdb[(size_t) std::max (0, k - 1)], c = gdb[(size_t) std::min (K - 1, k + 1)];
                gtmp[(size_t) k] = 0.25 * a + 0.5 * gdb[(size_t) k] + 0.25 * c;
                lin[(size_t) k] = std::exp (gtmp[(size_t) k] * 0.1151292546);
                const double mud = sk::clampd (-mudI[(size_t) k] / std::max (1.0, maxCut), 0.0, 1.0);
                sgain[(size_t) k] = monoFade[(size_t) k] * (1.0 - aNarrow * (0.5 * mud + 0.15 * region[(size_t) k]));
            }

            // apply, and measure what the ear would hear change
            double Eout = 0.0;
            for (int k = 0; k < K; ++k)
            {
                const double g = lin[(size_t) k], gs = g * sgain[(size_t) k];
                const double ymr = mr[(size_t) k] * g, ymi = mi[(size_t) k] * g, ysr = sr_[(size_t) k] * gs, ysi = si[(size_t) k] * gs;
                lr[(size_t) k] = ymr + ysr; li[(size_t) k] = ymi + ysi;      // (now the output spectrum)
                rr[(size_t) k] = ymr - ysr; ri[(size_t) k] = ymi - ysi;
                if (k >= kMin) Eout += wLoud[(size_t) k] * 0.5 * (lr[(size_t) k] * lr[(size_t) k] + li[(size_t) k] * li[(size_t) k] + rr[(size_t) k] * rr[(size_t) k] + ri[(size_t) k] * ri[(size_t) k]);
            }
            if (active && Eout > 1.0e-30) mlDb = cMatch * mlDb + (1.0 - cMatch) * dbOf (Ein / Eout);
            else mlDb *= cMatch;
            makeDb = matchOn ? sk::clampd (mlDb, -1.5, 3.5) : 0.0;
            const double gm = std::exp (makeDb * 0.1151292546);

            // debris: what the cuts took out (never the boosts), for Hear Removed and Heat
            if (wantDebris)
            {
                for (int k = 0; k < K; ++k)
                {
                    const double dm = 1.0 - std::min(1.0, lin[(size_t) k]), ds = 1.0 - std::min (1.0, lin[(size_t) k] * sgain[(size_t) k]);
                    const double dmr = mr[(size_t) k] * dm, dmi = mi[(size_t) k] * dm, dsr = sr_[(size_t) k] * ds, dsi = si[(size_t) k] * ds;
                    pack (k, dmr + dsr, dmi + dsi, dmr - dsr, dmi - dsi);
                }
                fft.run (yr.data(), yi.data(), true);
                for (int n = 0; n < N; ++n)
                {
                    const size_t s = (size_t) ((cnt + n) % N), w = (size_t) n;
                    accDL[s] += yr[w] * win[w] * 0.5; accDR[s] += yi[w] * win[w] * 0.5;
                }
            }

            for (int k = 0; k < K; ++k)
                pack (k, lr[(size_t) k] * gm, li[(size_t) k] * gm, rr[(size_t) k] * gm, ri[(size_t) k] * gm);
            fft.run (yr.data(), yi.data(), true);
            for (int n = 0; n < N; ++n)
            {
                const size_t s = (size_t) ((cnt + n) % N), w = (size_t) n;
                accL[s] += yr[w] * win[w] * 0.5; accR[s] += yi[w] * win[w] * 0.5;
            }
        }

        // Z = Y_L + i Y_R for a real L and R spectrum given for k = 0..N/2
        inline void pack (int k, double lre, double lim, double rre, double rim)
        {
            yr[(size_t) k] = lre - rim; yi[(size_t) k] = lim + rre;
            if (k > 0 && k < N / 2)
            {
                // the mirrored bin: conj (L) + i conj (R)
                yr[(size_t) (N - k)] = lre + rim; yi[(size_t) (N - k)] = -lim + rre;
            }
        }

        //======================================================================
        // Mud, harshness, punch and the cleaned-ness, from this hop's spectrum.
        void analyse (bool active)
        {
            // band levels
            std::array<double, NB> E {}, Lb {};
            double sumE = 0.0;
            for (int b = 0; b < NB; ++b)
            {
                double s = 0.0;
                for (int k = bandLo[(size_t) b]; k < bandHi[(size_t) b]; ++k) s += pw[(size_t) k];
                E[(size_t) b] = s / std::max (1, bandHi[(size_t) b] - bandLo[(size_t) b]);
                Lb[(size_t) b] = dbOf (E[(size_t) b] + 1.0e-20);
                sumE += E[(size_t) b];
            }
            if (first)
            {
                for (int b = 0; b < NB; ++b) { ls[(size_t) b] = Lb[(size_t) b]; slowE[(size_t) b] = E[(size_t) b]; }
                for (int k = 0; k < K; ++k) psm[(size_t) k] = pLong[(size_t) k] = pw[(size_t) k];
                first = false;
            }
            for (int b = 0; b < NB; ++b) ls[(size_t) b] = cLs * ls[(size_t) b] + (1.0 - cLs) * Lb[(size_t) b];

            // Mud reads the spectral *envelope*, not the band average: the loudest pair of bins (smoothed like the band levels) in
            // each band, the band widened to at least 200 Hz. A sparse harmonic series then reads as the smooth line through its
            // harmonics instead of bands that hold a harmonic next to bands that hold none (which looked like bumps: up to 3 dB off
            // clean harmonics). The overall tilt is taken out of the bins first (from the band averages) so a sloped spectrum does
            // not pull each window's loudest bin to one edge.
            for (int k = 0; k < K; ++k) pLong[(size_t) k] = cLs * pLong[(size_t) k] + (1.0 - cLs) * pw[(size_t) k];
            double slope = 0.0, icpt = 0.0;
            fitTilt (ls, slope, icpt);
            const double s0 = sk::clampd (slope, -40.0, 40.0);
            std::array<double, NB> lm {};
            for (int b = 0; b < NB; ++b)
            {
                double mx = 0.0;
                for (int k = envLo[(size_t) b]; k < envHi[(size_t) b]; ++k)
                    mx = std::max (mx, (pLong[(size_t) k] + pLong[(size_t) k + 1]) * std::exp (-s0 * lg2[(size_t) k] * 0.2302585093));
                lm[(size_t) b] = dbOf (mx + 1.0e-20);
            }
            double mxL = -400.0;
            for (int b = 0; b < NB; ++b) mxL = std::max (mxL, lm[(size_t) b]);

            // then the tilt that is left (a straight line in dB over log-frequency, from the *median* of the pairwise slopes, so a
            // hump a few bands wide does not bend it), and each band is compared with its neighbours
            fitTilt (lm, slope, icpt);
            std::array<double, NB> rs {};
            for (int b = 0; b < NB; ++b) rs[(size_t) b] = lm[(size_t) b] - (icpt + slope * centre[(size_t) b]);

            // excess of each band over the 40th percentile of its neighbours (dB)
            const double tol = 2.0 + 3.0 * (1.0 - sens);
            std::array<double, NB> exc {};
            for (int b = 0; b < NB; ++b)
            {
                exc[(size_t) b] = 0.0;
                if (! active || lm[(size_t) b] <= mxL - 65.0 || wMud[(size_t) b] <= 0.0) continue;
                std::array<double, 12> nb {}; int m = 0;
                for (int d = -8; d <= 8; ++d)
                {
                    if (d >= -3 && d <= 3) continue;   // (a hump is a few bands wide; its own shoulders are not the reference)
                    const int j = b + d;
                    if (j >= 0 && j < NB && lm[(size_t) j] >= mxL - 45.0) nb[(size_t) m++] = rs[(size_t) j];   // (not the empty bands above a low-passed source)
                }
                if (m < 3) continue;
                for (int i = 1; i < m; ++i)   // (insertion sort: at most 10 values)
                    for (int j = i; j > 0 && nb[(size_t) j] < nb[(size_t) (j - 1)]; --j) std::swap (nb[(size_t) j], nb[(size_t) (j - 1)]);
                const double ref = nb[(size_t) ((m * 2) / 5)];
                exc[(size_t) b] = std::min (8.0, std::max (0.0, rs[(size_t) b] - ref - tol));   // (capped: an empty neighbour must not make a note look like a mountain)
            }
            // A hump is broad. One note (a bass fundamental, a single harmonic) sits in a band or two and must be left alone, so a band
            // only counts as muddy when its neighbours are raised too (the smaller of its own excess and 1.3 x the mean of its neighbours')
            for (int b = 0; b < NB; ++b)
            {
                const double e = std::min (exc[(size_t) b], 0.65 * (exc[(size_t) std::max (0, b - 1)] + exc[(size_t) std::min (NB - 1, b + 1)]));
                const double target = -sk::clampd (e * 2.4, 0.0, maxCut) * wMud[(size_t) b] * aClean;
                double& g = mudG[(size_t) b];
                g = target < g ? cMudA * g + (1.0 - cMudA) * target : cMudR * g + (1.0 - cMudR) * target;
                if (std::abs (g) < 1.0e-9) g = 0.0;
            }

            // punch: a band against its own slow average
            const double eps = 1.0e-6 * (sumE / NB) + 1.0e-30;
            for (int b = 0; b < NB; ++b)
            {
                const double rd = dbOf ((E[(size_t) b] + eps) / (slowE[(size_t) b] + eps));
                double raw = rd > 0.0 ? std::min (rd * 0.6, 4.0) : std::max (rd * 0.25, -2.0);
                raw *= aPunch * wPunch[(size_t) b] * (active ? 1.0 : 0.0);
                double& g = punchG[(size_t) b];
                g = raw > g ? raw : cPunchR * g + (1.0 - cPunchR) * raw;
                if (std::abs (g) < 1.0e-9) g = 0.0;
                slowE[(size_t) b] = cSlow * slowE[(size_t) b] + (1.0 - cSlow) * E[(size_t) b];
            }

            // harshness: a bin against the local average *power* around it (a sixth of an octave either side). Power, not dB:
            // the comb of a voice's harmonics sits near its own average power, a lone ringing spike sticks out of it
            prefix[0] = 0.0;
            for (int k = 0; k < K; ++k)
            {
                psm[(size_t) k] = 0.5 * psm[(size_t) k] + 0.5 * pw[(size_t) k];
                dbk[(size_t) k] = dbOf (psm[(size_t) k] + 1.0e-20);
                prefix[(size_t) k + 1] = prefix[(size_t) k] + psm[(size_t) k];
            }
            const double thr = 3.5 + 5.0 * (1.0 - sens);
            const double floorDb = dbOf (sumE / NB + 1.0e-20) - 50.0;
            for (int k = 0; k < K; ++k)
            {
                double target = 0.0;
                if (active && k >= kRes0 && k < kRes1)
                {
                    const int w = std::max (4, (int) (k * 0.20));
                    const int lo = std::max (0, k - w), hi = std::min (K, k + w + 1);
                    const double mean = (prefix[(size_t) hi] - prefix[(size_t) lo]) / (hi - lo);
                    const double peak = dbk[(size_t) k] - dbOf (mean + 1.0e-20);
                    if (peak > thr && dbk[(size_t) k] > floorDb)
                        target = -sk::clampd ((peak - thr) * 1.25 * depthRes[(size_t) k] * aClean, 0.0, maxCut);
                }
                double& g = resG[(size_t) k];
                g = target < g ? target : cResR * g + (1.0 - cResR) * target;
                if (std::abs (g) < 1.0e-9) g = 0.0;
            }

            // how much cleaning is going on (drives Presence)
            double cm = 0.0, cr = 0.0; int n = 0;
            for (int b = 5; b < 20; ++b) { cm += -mudG[(size_t) b]; ++n; }
            int nr = 0;
            for (int k = kRes0; k < kRes1; ++k) { cr += -resG[(size_t) k]; ++nr; }
            const double c = (cm / std::max (1, n) + (nr > 0 ? 4.0 * cr / nr : 0.0)) / std::max (1.0, 0.5 * maxCut);
            cleanedness = 0.9 * cleanedness + 0.1 * sk::clampd (c, 0.0, 1.0);
        }

        //======================================================================
        double sr = 48000.0, hopS = 0.0107;
        int N = 2048, hop = 512, K = 1025, pos = 0, cnt = 0, kMin = 1, kRes0 = 8, kRes1 = 700;
        bool dirty = true, primed = false, first = true, matchOn = true;
        std::array<float, kNumParams> last {};
        Fft fft;
        sk::Limiter limiter;
        sk::Delta delta;
        std::array<sk::Biquad, 4> bpHp, bpLp;
        double heatEnv[2] = { 1.0e-4, 1.0e-4 };

        std::vector<double> win, inL, inR, accL, accR, accDL, accDR, zr, zi, yr, yi;
        std::vector<double> lr, li, rr, ri, mr, mi, sr_, si, pw, psm, dbk, prefix, resG, lin, sgain, mudI, gdb, gtmp;
        std::vector<double> wLoud, presShape, depthRes, monoFade, region, pLong, lg2;
        std::array<int, NB> bandLo {}, bandHi {}, envLo {}, envHi {};
        std::array<double, NB> centre {}, wMud {}, wPunch {}, ls {}, slowE {}, mudG {}, punchG {}, tonal {};
        std::array<int, 4100> ib0 {}, ib1 {};
        std::array<double, 4100> ifr {};

        double tClean = 0.55, tPunch = 0.3, tPres = 0.35, tHeat = 0.0, tNarrow = 0.2, tListen = 0.0, tOut = 1.0;
        double aClean = 0.55, aPunch = 0.3, aPres = 0.35, aHeat = 0.0, aNarrow = 0.2, cMain = 1.0, cListen = 0.0, cOut = 1.0;
        double maxCut = 6.0, sens = 0.5, smoothF = 0.99;
        double cLs = 0.9, cSlow = 0.9, cMudA = 0.8, cMudR = 0.96, cPunchR = 0.85, cResR = 0.85, cParam = 0.8, cMatch = 0.97;
        double cleanedness = 0.0, mlDb = 0.0, makeDb = 0.0;
    };
}
