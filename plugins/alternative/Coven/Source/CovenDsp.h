#pragma once

// Coven - SFX: the engine. Plain C++ (no JUCE), no allocation or locks in the audio path.
//
// Signal path of a layer (all channels the same, detection on the channel mean):
//   input -> delay line (fixed latency LAT, read LAT + shift: time alignment, 20 ms crossfade on a
//   change) -> polarity (10 ms ramp) -> low cut (4th-order high-pass, crossfaded in, corner glides)
//   -> carve (24 SVF bells, gains through the bands' interaction inverse) -> Role Shape (the role's
//   high-pass / low-pass / bell and a compressor, kShapes) -> gain (Weight + the compressor's make-up +
//   Make-up + Output) -> out.
// Analysis runs once per frame (F samples on the host timeline grid) on the frame kLag frames back,
// for this layer's own input and for the other layers (registry or sidechain: the same data), so
// it never depends on the order or the block sizes the host uses.
//
// Sizes: F = 256 samples up to 50 kHz (512 to 100 kHz, 1024 above), LAT = 4 F (1024 samples,
// 21.3 ms at 48 kHz, 23.2 ms at 44.1 kHz), decision lag kLag = 8 frames (2048 samples).

#include "SkSpatial.h"
#include "SkLayout.h"
#include "CovenAnalysis.h"
#include "CovenLink.h"
#include "CovenMaster.h"
#include "CovenMemory.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

namespace cov
{
    constexpr int MaxCh = 8;
    constexpr double kPi = 3.14159265358979323846;

    struct Bq
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        inline double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        void reset() { z1 = z2 = 0; }
        void set (double B0, double B1, double B2, double A0, double A1, double A2) { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; }
        void setBp (double sr, double f, double q)   // 0 dB peak
        {
            const double w = 2 * kPi * f / sr, al = std::sin (w) / (2 * q), c = std::cos (w);
            set (al, 0, -al, 1 + al, -2 * c, 1 - al);
        }
        void setLp (double sr, double f, double q)
        {
            const double w = 2 * kPi * f / sr, al = std::sin (w) / (2 * q), c = std::cos (w);
            set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
        }
    };

    // Simper's trapezoidal SVF (stable under modulation).
    struct SvfCoef { double a1 = 0, a2 = 0, a3 = 0, m1 = 0, k = 0; };
    struct SvfState { double ic1 = 0, ic2 = 0; void reset() { ic1 = ic2 = 0; } };
    inline SvfCoef bellCoef (double g, double q, double db)
    {
        SvfCoef c; const double A = std::pow (10.0, db / 40.0);
        c.k = 1.0 / (q * A); c.a1 = 1.0 / (1.0 + g * (g + c.k)); c.a2 = g * c.a1; c.a3 = g * c.a2; c.m1 = c.k * (A * A - 1.0);
        return c;
    }
    inline SvfCoef hpCoef (double g, double q)
    {
        SvfCoef c; c.k = 1.0 / q; c.a1 = 1.0 / (1.0 + g * (g + c.k)); c.a2 = g * c.a1; c.a3 = g * c.a2; return c;
    }
    inline void svfTick (const SvfCoef& c, SvfState& s, double v0, double& v1, double& v2)
    {
        const double v3 = v0 - s.ic2;
        v1 = c.a1 * s.ic1 + c.a2 * v3;
        v2 = s.ic2 + c.a2 * s.ic1 + c.a3 * v3;
        s.ic1 = 2 * v1 - s.ic1; s.ic2 = 2 * v2 - s.ic2;
    }

    // BS.1770 K weighting (power) at a frequency, for the band loudness estimate.
    inline double kWeight (double f)
    {
        const double x = (f / 1500.0) * (f / 1500.0), shelf = (1.0 + x * 2.5119) / (1.0 + x);
        const double h = std::pow (f / 38.0, 4.0);
        return shelf * h / (1.0 + h);
    }

    class Dsp
    {
    public:
        using View = cov::View;
        enum Command { cmdResetAnalysis = 0, cmdCapture = 1, cmdClearCapture = 2, cmdRelearnAlign = 3, cmdListenOn = 4, cmdListenOff = 5 };
        enum CaptureState { capIdle = 0, capArmed = 1, capRecording = 2, capReady = 3 };
        static constexpr double kBellQ = 2.5;
        static constexpr double kCaptureSeconds = 8.0;

        Dsp() { s_.box = &box; }
        Dsp (const Dsp& o) : s_ (o.s_), box (o.box), cap (o.cap) { s_.box = &box; }
        Dsp& operator= (const Dsp& o)
        {
            // the kit's Lock Randomness restart: everything from the copy, but this instance keeps its
            // registry slot (Handle) and its capture buffer (Capture's assignment keeps its own)
            if (this == &o) return *this;
            s_ = o.s_;
            box = o.box;            // (keeps what this instance learned, to start from it)
            s_.box = &box;
            cap.state.store (capIdle);
            cap.n = 0;
            return *this;
        }

        //======================================================================
        void prepare (double sampleRate)
        {
            box.pending = box.mem.valid;
            st().prepare (sampleRate);
            cap.prepare (sampleRate);
        }
        void reset() { st().resetAll(); }
        void regenerate (unsigned int) {}
        int getLatencySamples() const { return s_.LAT; }
        void setOutput (sk::OutMode m, double) { s_.outMode = m; }
        void command (int c)
        {
            if (c == cmdResetAnalysis) { box.forget(); st().resetAnalysis(); st().fit.newSet(); st().chain.mem = MasterMemory{}; st().chain.reset(); }
            else if (c == cmdRelearnAlign) { box.forget(); st().resetAlign(); }
            else if (c == cmdListenOn) { st().listenKey = true; st().listenFrames = 0; }
            else if (c == cmdListenOff) st().listenKey = false;
            else if (c == cmdCapture) { cap.n = 0; cap.silent = 0; cap.state.store (capArmed); }
            else if (c == cmdClearCapture) { cap.state.store (capIdle); cap.n = 0; }
        }
        void setPlayhead (long long samplePos, bool valid) { st().playhead (samplePos, valid); }
        void setLayoutMask (int mask) { st().lay.set (mask); }   // the kit says which slots the host has (quad = L R Ls Rs)
        void sidechain (const double* sc, int numSc) { st().sidechainIn (sc, numSc); }
        void setParams (const float* v) { box.takeStaged(); st().params (v); }
        void setOffline (bool o) { s_.offline = o; }
        void setHostFlags (bool locked, bool bypassed) { s_.locked = locked; s_.bypassed = bypassed; }
        // what was learned, saved with the session (message thread; the audio thread goes on)
        std::string saveExtra() const { return box.save(); }
        bool loadExtra (const std::string& s) { return box.load (s); }

        inline void process (double inL, double inR, double* out)
        {
            const double in[MaxCh] = { inL, inR, 0, 0, 0, 0, 0, 0 };
            processMulti (in, 2, out);
        }
        inline void processMulti (const double* in, int numIn, double* out)
        {
            st().tick (in, numIn, out);
            if (cap.state.load (std::memory_order_relaxed) != capIdle) cap.push (out[0], out[1], s_.outMode);
        }

        void fillView (View& v) const
        {
            v = s_.vw;
            v.captureState = cap.state.load (std::memory_order_acquire);
            v.captureSeconds = (float) (cap.n / std::max (1.0, s_.sr));
        }

        // Master capture for the drag-out: after cmdCapture the next sound (from the first sample
        // over -60 dBFS until 1.5 s of silence or 8 s) of the output, folded to stereo. When
        // captureState() == capReady the audio thread no longer writes it; copy it with
        // copyCapture() on the message thread (allocates), then render / drag it out.
        int captureState() const { return cap.state.load (std::memory_order_acquire); }
        bool copyCapture (std::vector<std::vector<float>>& out, double& sampleRate) const
        {
            if (captureState() != capReady) return false;
            out.assign (2, std::vector<float> ((size_t) cap.n));
            for (int i = 0; i < cap.n; ++i) { out[0][(size_t) i] = cap.buf[(size_t) (2 * i)]; out[1][(size_t) i] = cap.buf[(size_t) (2 * i + 1)]; }
            sampleRate = s_.sr;
            return true;
        }

        // for tests and the editor
        int registrySlot() const { return s_.handle.index(); }
        int frameSize() const { return s_.F; }

    private:
        //======================================================================
        struct Capture
        {
            std::vector<float> buf; int cap = 0, n = 0, silent = 0, silentMax = 0; double gate = 0.001;
            std::atomic<int> state { 0 };
            Capture() = default;
            Capture (const Capture& o) : buf (o.buf), cap (o.cap), n (0), silentMax (o.silentMax) {}
            Capture& operator= (const Capture&) { return *this; }
            void prepare (double sr)
            {
                cap = (int) (kCaptureSeconds * sr);
                buf.assign ((size_t) (2 * cap), 0.0f);
                silentMax = (int) (1.5 * sr);
                n = 0; state.store (capIdle);
            }
            inline void push (double l, double r, sk::OutMode)
            {
                const int s = state.load (std::memory_order_relaxed);
                const double a = std::max (std::abs (l), std::abs (r));
                if (s == capArmed) { if (a < gate) return; state.store (capRecording, std::memory_order_relaxed); n = 0; silent = 0; }
                else if (s != capRecording) return;
                if (n < cap) { buf[(size_t) (2 * n)] = (float) l; buf[(size_t) (2 * n + 1)] = (float) r; ++n; }
                silent = a < gate * 0.3 ? silent + 1 : 0;
                if (n >= cap || silent >= silentMax) { n = std::max (0, n - (silent >= silentMax ? silent - (int) (0.1 * silentMax) : 0)); state.store (capReady, std::memory_order_release); }
            }
        };

        //======================================================================
        struct State
        {
            // sizes
            double sr = 48000.0; int srHz = 48000;
            int F = 256, Fsh = 8, LAT = 1024, D = 16, M = 30, maxShift = 480, dlSize = 4096, dlMask = 4095;
            sk::OutMode outMode = sk::OutMode::stereo;
            int nch = 2;
            sk::Layout lay;

            // parameters
            int role = rCustom, group = 1, linkMode = linkAuto, scHolds = 0, speed = 1, lowEnd = mOff, alignMode = mOff, polMode = mOff;
            double depth = 0, maxCut = 6, lowCut = 80, alignRange = 10, alignShiftMs = 0, weight = 50, outDb = 0, makeupDb = 0;
            bool keepLoud = true;
            float lastP[kNumParams] = {}; bool havePars = false;

            // clock
            long long runPos = 0, curTag = 0; int idx = 0; bool clockValid = false;
            std::vector<float> frameBuf, scBuf; bool scBusFrame = false, scBusNow = false;
            link::FrameStore myStore, scStore;
            link::Peers peers;
            link::Handle handle;
            std::vector<double> oth;

            // analysis filters
            Bq bpMe[kBands], bpOth[kBands], bpProc[kLowBands];      // 4th-order bands: two sections each
            Bq bpMe2[kBands], bpOth2[kBands], bpProc2[kLowBands];
            // bands from kFiltBands up: a 4F-point FFT (Hann) of this layer + i * the others, every frame
            static constexpr int kFiltBands = 11;   // 0..10 (up to 475 Hz) on filters
            int NF = 1024, hp = 0; double fftNorm = 1;
            std::vector<double> hMe, hOth, win, fre, fim, twc, tws; std::vector<int> rev;
            int binLo[kBands] = {}, binHi[kBands] = {};
            double ngInv[kBands] = {};   // filter bands: 1 / their white-noise gain over the band's width (so noise reads like the FFT bands)
            double smNum = 0, smNumP = 0, smDen = 0; bool lastActive = false;   // Master: the stack's mud, weighted, 3 s
            Bq hpOnMe, hpOnOth, lpMe[2], lpOth[2];
            double envMe = 0, envOth = 0, envC = 0;
            int decim = 0;
            std::vector<double> hOnMe, hOnOth, hLoMe, hLoOth, aOn, aLo; int hMask = 0; long long hN = 0;
            double eOnMe = 0, eOnOth = 0, eLoMe = 0, eLoOth = 0, lam = 0.9999;
            double onPrev1Me = 0, onPrev2Me = 0, onPrev1Oth = 0, onPrev2Oth = 0;

            // band statistics
            double emS[kBands] = {}, eoS[kBands] = {}, emL[kBands] = {}, eoL[kBands] = {};
            double cEm[kLowBands] = {}, cEo[kLowBands] = {}, cC[kLowBands] = {}, cEp[kLowBands] = {}, cCp[kLowBands] = {};
            double kw[kBands] = {}, fc[kBands] = {}, yieldB[kBands] = {}, tiltB[kBands] = {};
            double binv[kBands][kBands] = {};
            double gBell[kBands] = {};
            double scLevel = 0;
            double mudNum = 0, mudNumP = 0, mudDen = 0;   // mud: dB this layer adds, weighted by the others' presence (3 s)
            long long frames = 0, activeFrames = 0;

            // decisions
            double cutDb[kBands] = {}, carveTgt[kBands] = {}, carveApp[kBands] = {}, carveCur[kBands] = {};
            SvfCoef bell[kBands]; bool bellOn[kBands] = {};
            double hpTarget = 80, hpCur = 80, hpMixT = 0, hpMix = 0; SvfCoef hp1, hp2; bool hpLive = false;
            int shTarget = 0, dCur = 1024, dOld = 1024, dNew = 1024; double xf = 1.0, xfStep = 0.001; bool xfOn = false;
            double sgn = 1.0, sgnT = 1.0, sgnStep = 0.002;
            double compDb = 0, weightDb = 0, gainT = 1.0, gain = 1.0, gainC = 0.001;
            int transport = tNone, seenOthers = 0;
            double lastDepth = -1; double lateMs = 0, conf = 0, lowCorrNow = 0, lowCorrFound = 0; int alignState = 0;
            int subN = 0, subMax = 32;

            // Role Shape: amount glides (50 ms); a role change fades the old shape out first
            double shAmtT = 0, shAmt = 0, shStep = 0.001; int shRole = rCustom; bool shOn = false, shDirty = true;
            SvfCoef shHp1, shHp2, shLp1, shLp2, shBell; bool shBellOn = false;
            SvfState shHpSt1[MaxCh], shHpSt2[MaxCh], shLpSt1[MaxCh], shLpSt2[MaxCh], shBellSt[MaxCh];
            double cEnv = 0, cGr = 0, cDetC = 0, cAttC = 0, cRelC = 0, cThr = 0, cSlope = 0;   // compressor (cSlope = 1 - 1 / ratio)
            double pPre = 0, pPost = 0, grMax = 0, PiL = 0, PoL = 0, shCompLost = 0, shMkDb = 0, grView = 0;
            double shapeB[kBands] = {}, shapeLost = 0, carveLost = 0, carveMade = 0;

            // output path
            std::vector<double> dl[MaxCh]; int wp = 0;
            SvfState bellSt[MaxCh][kBands], hpSt1[MaxCh], hpSt2[MaxCh];

            View vw;

            // what was learned, and the Master (1.12)
            MemoryBox* box = nullptr;
            bool offline = false, locked = false, bypassed = false;
            double learned = 0, sinceSave = 0, aloneFor = 0; bool known = false, holding = false, letGo = false, wasActive = false;   // seconds of sound with the others; ...
            int alignOdd = 0;                       // frames of sound that say the layer is in place without its shift
            double coreT = 1, core = 1, userT = 1, user = 1;   // the gain apart: Weight + the compressor's make-up / Make-up + Output
            KFilter kRaw[2], kOut[2], kBus[2]; std::vector<float> four; double fIn = 0, fOut = 0, lIn = 0, lOut = 0, lN = 0;
            link::Masters masters; bool rawT = false; double rawMix = 0, rawStep = 0.001;   // the Master's listen key: the layer plays raw
            MasterFit fit; MasterChain chain; link::FrameStore busL, busR; std::vector<float> busBl, busBr;
            bool matchOn = false, listenKey = false; double glueAmt = 0, throughMs = 30; long long listenFrames = 0;

            //------------------------------------------------------------------
            void prepare (double sampleRate)
            {
                sr = sampleRate; srHz = (int) std::lround (sr);
                const int sc = sr <= 50000.0 ? 1 : (sr <= 100000.0 ? 2 : 4);
                F = 256 * sc; Fsh = sc == 1 ? 8 : (sc == 2 ? 9 : 10);
                LAT = 4 * F; D = 16 * sc;
                maxShift = (int) std::ceil (0.010 * sr);
                M = (maxShift + D - 1) / D;
                dlSize = 4096 * sc; dlMask = dlSize - 1;
                frameBuf.assign ((size_t) F, 0.0f); scBuf.assign ((size_t) F, 0.0f);
                oth.assign ((size_t) F, 0.0);
                myStore.prepare (F); scStore.prepare (F); peers.prepare (F);
                for (auto& d : dl) d.assign ((size_t) dlSize, 0.0);
                int hs = 1; while (hs < 4 * M + 4) hs <<= 1;
                hMask = hs - 1;
                hOnMe.assign ((size_t) hs, 0.0); hOnOth.assign ((size_t) hs, 0.0); hLoMe.assign ((size_t) hs, 0.0); hLoOth.assign ((size_t) hs, 0.0);
                aOn.assign ((size_t) (2 * M + 1), 0.0); aLo.assign ((size_t) (2 * M + 1), 0.0);
                lam = std::exp (-1.0 / (4.0 * sr / D));
                envC = 1.0 - std::exp (-1.0 / (0.0005 * sr));
                xfStep = 1.0 / (0.020 * sr); sgnStep = 2.0 / (0.010 * sr);
                gainC = 1.0 - std::exp (-1.0 / (0.020 * sr));
                subMax = 32;
                shStep = (double) subMax / (0.050 * sr); shDirty = true;

                // two equal sections narrow the -3 dB band by 0.6436: Q is lowered to keep the band's width
                const double qb = 0.6436 / (std::pow (1000.0, 0.5 / kBands) - std::pow (1000.0, -0.5 / kBands));
                for (int b = 0; b < kBands; ++b)
                {
                    fc[b] = bandCentre (b);
                    const double f = std::min (fc[b], 0.45 * sr);
                    bpMe[b].setBp (sr, f, qb); bpOth[b].setBp (sr, f, qb); bpMe2[b] = bpMe[b]; bpOth2[b] = bpOth[b];
                    {
                        double ng = 0; const int steps = 4000;
                        for (int i = 0; i < steps; ++i)
                        {
                            const double ff = 5.0 * std::pow (sr * 0.49 / 5.0, (i + 0.5) / steps), df = ff * std::log (sr * 0.49 / 5.0) / steps;
                            const double u = qb * (ff / f - f / ff), h = 1.0 / (1.0 + u * u);
                            ng += h * h * df;
                        }
                        ngInv[b] = (bandLo (b + 1) - bandLo (b)) / ng;
                    }
                    if (b < kLowBands) { bpProc[b].setBp (sr, f, qb); bpProc2[b] = bpProc[b]; }
                    kw[b] = kWeight (fc[b]);
                    tiltB[b] = spectralTilt (fc[b]);
                    gBell[b] = std::tan (kPi * f / sr);
                }
                hpOnMe.setBp (sr, 1.0, 1.0);
                {   // first-order-ish high-pass at 150 Hz (as a biquad: b = (1, -1, 0) / (1 + a))
                    const double a = std::exp (-2 * kPi * 150.0 / sr);
                    hpOnMe.set ((1 + a) / 2, -(1 + a) / 2, 0, 1, -a, 0); hpOnOth = hpOnMe;
                }
                lpMe[0].setLp (sr, 250.0, 0.5412); lpMe[1].setLp (sr, 250.0, 1.3066); lpOth[0] = lpMe[0]; lpOth[1] = lpMe[1];

                NF = 4 * F;
                hMe.assign ((size_t) NF, 0.0); hOth.assign ((size_t) NF, 0.0); win.assign ((size_t) NF, 0.0);
                fre.assign ((size_t) NF, 0.0); fim.assign ((size_t) NF, 0.0); twc.assign ((size_t) (NF / 2), 0.0); tws.assign ((size_t) (NF / 2), 0.0); rev.assign ((size_t) NF, 0);
                double w2 = 0;
                for (int i = 0; i < NF; ++i) { win[(size_t) i] = 0.5 - 0.5 * std::cos (2 * kPi * (i + 0.5) / NF); w2 += win[(size_t) i] * win[(size_t) i]; }
                fftNorm = 2.0 / (NF * w2);
                for (int i = 0; i < NF / 2; ++i) { twc[(size_t) i] = std::cos (2 * kPi * i / NF); tws[(size_t) i] = -std::sin (2 * kPi * i / NF); }
                int bits = 0; while ((1 << bits) < NF) ++bits;
                for (int i = 0; i < NF; ++i) { int r = 0; for (int k = 0; k < bits; ++k) if (i & (1 << k)) r |= 1 << (bits - 1 - k); rev[(size_t) i] = r; }
                for (int b = kFiltBands; b < kBands; ++b)
                {
                    binLo[b] = std::max (1, (int) std::ceil (bandLo (b) * NF / sr));
                    binHi[b] = std::min (NF / 2 - 1, (int) std::ceil (bandLo (b + 1) * NF / sr) - 1);
                }

                // the bells' interaction: dB at centre i of bell j with -6 dB, then its inverse
                double B[kBands][kBands];
                const double A = std::pow (10.0, -6.0 / 40.0);
                for (int i = 0; i < kBands; ++i)
                    for (int j = 0; j < kBands; ++j)
                    {
                        const double w = gBell[i] / gBell[j], u = 1 - w * w;
                        const double num = u * u + (w * A / kBellQ) * (w * A / kBellQ), den = u * u + (w / (kBellQ * A)) * (w / (kBellQ * A));
                        B[i][j] = 10.0 * std::log10 (num / den) / -6.0;
                    }
                invert (B, binv);
                for (int i = 0; i < 2; ++i) { kRaw[i].prepare (sr); kOut[i].prepare (sr); kBus[i].prepare (sr); }
                four.assign ((size_t) (4 * F), 0.0f); busBl.assign ((size_t) F, 0.0f); busBr = busBl; busL.prepare (F); busR.prepare (F);
                rawStep = 1.0 / (0.020 * sr);
                fit.prepare (sr, F); chain.prepare (sr);
                resetAll();
            }

            static void invert (double (&a)[kBands][kBands], double (&inv)[kBands][kBands])
            {
                for (int i = 0; i < kBands; ++i) for (int j = 0; j < kBands; ++j) inv[i][j] = i == j ? 1.0 : 0.0;
                for (int c = 0; c < kBands; ++c)
                {
                    int p = c; for (int r = c + 1; r < kBands; ++r) if (std::abs (a[r][c]) > std::abs (a[p][c])) p = r;
                    for (int j = 0; j < kBands; ++j) { std::swap (a[c][j], a[p][j]); std::swap (inv[c][j], inv[p][j]); }
                    const double d = a[c][c];
                    for (int j = 0; j < kBands; ++j) { a[c][j] /= d; inv[c][j] /= d; }
                    for (int r = 0; r < kBands; ++r)
                        if (r != c && a[r][c] != 0.0)
                        {
                            const double m = a[r][c];
                            for (int j = 0; j < kBands; ++j) { a[r][j] -= m * a[c][j]; inv[r][j] -= m * inv[c][j]; }
                        }
                }
            }

            void resetAnalysis()
            {
                for (int b = 0; b < kBands; ++b) { emS[b] = eoS[b] = emL[b] = eoL[b] = 0; bpMe[b].reset(); bpOth[b].reset(); bpMe2[b].reset(); bpOth2[b].reset(); }
                for (int b = 0; b < kLowBands; ++b) { cEm[b] = cEo[b] = cC[b] = cEp[b] = cCp[b] = 0; bpProc[b].reset(); bpProc2[b].reset(); }
                frames = activeFrames = 0; learned = sinceSave = aloneFor = 0; known = holding = letGo = wasActive = false; lIn = lOut = lN = 0;
                mudNum = mudNumP = mudDen = 0; smNum = smNumP = smDen = 0;
                resetAlign();
            }
            void resetAlign()
            {
                std::fill (hOnMe.begin(), hOnMe.end(), 0.0); std::fill (hOnOth.begin(), hOnOth.end(), 0.0);
                std::fill (hLoMe.begin(), hLoMe.end(), 0.0); std::fill (hLoOth.begin(), hLoOth.end(), 0.0);
                std::fill (aOn.begin(), aOn.end(), 0.0); std::fill (aLo.begin(), aLo.end(), 0.0);
                eOnMe = eOnOth = eLoMe = eLoOth = 0; hN = 0; decim = 0;
                envMe = envOth = 0; onPrev1Me = onPrev2Me = onPrev1Oth = onPrev2Oth = std::log (1e-3);
                hpOnMe.reset(); hpOnOth.reset(); for (auto& f : lpMe) f.reset(); for (auto& f : lpOth) f.reset();
                lateMs = 0; conf = 0; alignOdd = 0;
            }
            void resetAll()
            {
                runPos = 0; curTag = 0; idx = 0; clockValid = false;
                std::fill (frameBuf.begin(), frameBuf.end(), 0.0f); std::fill (scBuf.begin(), scBuf.end(), 0.0f);
                std::fill (hMe.begin(), hMe.end(), 0.0); std::fill (hOth.begin(), hOth.end(), 0.0); hp = 0;
                myStore.reset(); scStore.reset(); peers.reset();
                for (auto& d : dl) std::fill (d.begin(), d.end(), 0.0);
                wp = 0;
                for (int c = 0; c < MaxCh; ++c) { for (auto& s : bellSt[c]) s.reset(); hpSt1[c].reset(); hpSt2[c].reset(); }
                for (int b = 0; b < kBands; ++b) { cutDb[b] = carveTgt[b] = carveApp[b] = carveCur[b] = 0; bellOn[b] = false; }
                resetShape(); shAmt = 0; shOn = false; shRole = role; shDirty = true;
                PiL = PoL = shCompLost = shMkDb = grView = 0; pPre = pPost = grMax = 0; carveLost = carveMade = 0;
                hpMix = hpMixT = 0; hpLive = false; hpCur = hpTarget = 80;
                shTarget = 0; dCur = dOld = dNew = LAT; xf = 1; xfOn = false;
                sgn = sgnT = 1.0; compDb = weightDb = 0; gainT = gain = std::pow (10.0, outDb / 20.0);
                transport = tNone; seenOthers = 0; scLevel = 0; alignState = 0; lowCorrNow = 0;
                subN = 0;
                coreT = core = 1; userT = user = std::pow (10.0, outDb / 20.0); rawT = false; rawMix = 0; masters.reset();
                for (int i = 0; i < 2; ++i) { kRaw[i].reset(); kOut[i].reset(); kBus[i].reset(); }
                std::fill (four.begin(), four.end(), 0.0f); fIn = fOut = lIn = lOut = lN = 0; busL.reset(); busR.reset();
                fit.reset(); chain.reset();
                resetAnalysis();
                vw = View{}; vw.latency = LAT;
            }

            void resetShape()
            {
                for (int c = 0; c < MaxCh; ++c) { shHpSt1[c].reset(); shHpSt2[c].reset(); shLpSt1[c].reset(); shLpSt2[c].reset(); shBellSt[c].reset(); }
                cEnv = 0; cGr = 0;
            }
            // the shape's filters and compressor at the running amount (each sub-block while it glides)
            void shapeCoefs()
            {
                const ShapeInfo& si = kShapes[shRole];
                const double a = shAmt, ny = 0.45 * sr;
                if (si.hpOrder)
                {
                    const double g = std::tan (kPi * std::min (shapeHp (shRole, a), ny) / sr);
                    if (si.hpOrder == 4) { shHp1 = hpCoef (g, 0.5412); shHp2 = hpCoef (g, 1.3066); } else shHp1 = hpCoef (g, 0.70710678);
                }
                if (si.lpOrder)
                {
                    const double g = std::tan (kPi * std::min (shapeLp (shRole, a), ny) / sr);
                    if (si.lpOrder == 4) { shLp1 = hpCoef (g, 0.5412); shLp2 = hpCoef (g, 1.3066); } else shLp1 = hpCoef (g, 0.70710678);
                }
                shBellOn = si.bellDb != 0.0;
                if (shBellOn) shBell = bellCoef (std::tan (kPi * std::min (si.bellHz, ny) / sr), si.bellQ, si.bellDb * a);
                cThr = si.thrDb; cSlope = 1.0 - 1.0 / (1.0 + (si.ratio - 1.0) * a);
                cDetC = 1.0 - std::exp (-1.0 / (0.001 * si.detMs * sr));
                cAttC = 1.0 - std::exp (-1.0 / (0.001 * si.attMs * sr));
                cRelC = 1.0 - std::exp (-1.0 / (0.001 * si.relMs * sr));
            }

            //------------------------------------------------------------------
            void params (const float* v)
            {
                if (havePars && std::memcmp (v, lastP, sizeof (lastP)) == 0) { if (box->pending) recall(); return; }
                std::memcpy (lastP, v, sizeof (lastP)); havePars = true;
                role = std::clamp ((int) std::lround (v[pRole]), 0, kNumRoles - 1);
                group = std::clamp ((int) std::lround (v[pGroup]), 1, 16);
                linkMode = std::clamp ((int) std::lround (v[pLink]), 0, 2);
                scHolds = (int) std::lround (v[pScHolds]) != 0 ? 1 : 0;
                depth = std::clamp ((double) v[pDepth], 0.0, 100.0) / 100.0;
                maxCut = std::clamp ((double) v[pMaxCut], 1.0, 12.0);
                speed = std::clamp ((int) std::lround (v[pSpeed]), 0, 2);
                keepLoud = v[pKeepLoud] > 0.5f;
                lowEnd = std::clamp ((int) std::lround (v[pLowEnd]), 0, 2);
                lowCut = std::clamp ((double) v[pLowCut], 20.0, 400.0);
                alignMode = std::clamp ((int) std::lround (v[pAlign]), 0, 2);
                alignRange = std::clamp ((double) v[pAlignRange], 1.0, 10.0);
                alignShiftMs = std::clamp ((double) v[pAlignShift], -10.0, 10.0);
                polMode = std::clamp ((int) std::lround (v[pPolarity]), 0, 2);
                weight = std::clamp ((double) v[pWeight], 0.0, 100.0);
                outDb = std::clamp ((double) v[pOutput], -12.0, 12.0);
                makeupDb = std::clamp ((double) v[pMakeup], -12.0, 12.0);
                shAmtT = roleHasShape (role) ? std::clamp ((double) v[pRoleShape], 0.0, 100.0) / 100.0 : 0.0;
                for (int b = 0; b < kBands; ++b) { yieldB[b] = roleYield (role, fc[b]); shapeB[b] = shapeDb (role, shAmtT, fc[b]); }
                // decisions that follow a parameter at once (the rest are made per frame)
                if (role == rMaster) { for (auto& c : carveTgt) c = 0; for (auto& c : carveApp) c = 0; for (auto& c : cutDb) c = 0; hpMixT = 0; shTarget = 0; sgnT = 1; compDb = weightDb = 0; }
                if (alignMode == mManual && ! isMaster()) shTarget = clampShift ((int) std::lround (alignShiftMs * 0.001 * sr));
                if (alignMode == mOff) shTarget = 0;
                if (polMode == mOff) sgnT = 1.0; else if (polMode == mManual) sgnT = -1.0;
                if (lowEnd == mOff) hpMixT = 0;
                else if (lowEnd == mManual && ! isMaster()) { hpTarget = lowCut; hpMixT = 1; }
                if (depth == 0 && lowEnd == mOff) { for (int b = 0; b < kBands; ++b) { cutDb[b] = carveTgt[b] = carveApp[b] = 0; } compDb = 0; }
                matchOn = v[pMatch] > 0.5f; glueAmt = std::clamp ((double) v[pGlue], 0.0, 100.0) / 100.0; throughMs = std::clamp ((double) v[pThrough], 10.0, 60.0);
                chain.setParams (matchOn && isMaster(), isMaster() ? glueAmt : 0.0, throughMs);
                updateGain();
                if (box->pending) recall();
            }
            // Start from what was learned before (the same role): the averages, the decisions made from them, and every glide at its end.
            void recall()
            {
                box->pending = false;
                const LayerMemory& m = box->mem;
                if (! m.valid || m.role != role) return;
                if (isMaster()) { chain.mem = m.ms; chain.recall(); return; }
                for (int b = 0; b < kBands; ++b) { emS[b] = m.emS[b]; eoS[b] = m.eoS[b]; emL[b] = m.emL[b]; eoL[b] = m.eoL[b]; }
                for (int b = 0; b < kLowBands; ++b) { cEm[b] = m.coh[0][b]; cEo[b] = m.coh[1][b]; cC[b] = m.coh[2][b]; cEp[b] = m.coh[3][b]; cCp[b] = m.coh[4][b]; }
                eOnMe = m.e4[0]; eOnOth = m.e4[1]; eLoMe = m.e4[2]; eLoOth = m.e4[3];
                const double step = 1000.0 * D / sr;
                for (int l = -M; l <= M; ++l)
                {
                    const double x = std::clamp (l * step / m.stepMs + m.M, 0.0, 2.0 * m.M); const int i = std::min ((int) x, 2 * m.M - 1); const double u = x - i;
                    aOn[(size_t) (l + M)] = m.aOn[i] + u * (m.aOn[i + 1] - m.aOn[i]); aLo[(size_t) (l + M)] = m.aLo[i] + u * (m.aLo[i + 1] - m.aLo[i]);
                }
                PiL = m.PiL; PoL = m.PoL; compDb = m.compDb; learned = m.heard; known = true; holding = true; letGo = false; aloneFor = 0;
                if (alignMode == mAuto && ! isAnchor()) shTarget = clampShift ((int) std::lround (m.shiftMs * 0.001 * sr));
                if (polMode == mAuto && ! isAnchor()) sgnT = m.sign;
                if (lowEnd == mAuto && ! isAnchor()) { hpTarget = m.hpTarget; hpMixT = m.hpMix; }
                shMkDb = keepLoud && shAmtT > 0 ? m.shMk : 0.0;
                decide();
                // no glides: the first sample already sounds as the last one did
                dCur = dOld = dNew = LAT + shTarget; xfOn = false; xf = 1; sgn = sgnT;
                for (int b = 0; b < kBands; ++b) { carveCur[b] = carveApp[b]; bellOn[b] = carveCur[b] != 0.0; if (bellOn[b]) bell[b] = bellCoef (gBell[b], kBellQ, carveCur[b]); }
                hpMix = hpMixT; hpCur = hpTarget; hpLive = hpMix > 0; if (hpLive) { const double g = std::tan (kPi * std::min (hpCur, 0.45 * sr) / sr); hp1 = hpCoef (g, 0.5412); hp2 = hpCoef (g, 1.3066); }
                shRole = role; shAmt = shAmtT; shOn = shAmt > 0; if (shOn) { shapeCoefs(); shDirty = false; }
                updateGain(); gain = gainT; core = coreT; user = userT;
            }
            // Keep what is known now: at the end of each sound, and once a second in a long one. Never in a bounce (two bounces are the same),
            // never while nobody is seen, and with Lock Randomness on only until it has heard enough (then every play starts the same).
            void remember()
            {
                sinceSave = 0;
                LayerMemory& m = box->mem;
                if (offline || (locked && m.valid && m.role == role && m.heard >= 3.0)) return;
                if (isMaster())
                {
                    if (listenKey) return;
                    const MasterMemory now = chain.now(); if (! now.valid) return;
                    m = LayerMemory{}; m.valid = true; m.role = role; m.ms = now; m.heard = now.heard; box->publish();
                    return;
                }
                if (transport == tNone || learned < 0.3) return;
                m.valid = true; m.role = role; m.heard = learned; m.stepMs = 1000.0 * D / sr; m.M = M;
                for (int b = 0; b < kBands; ++b) { m.emS[b] = emS[b]; m.eoS[b] = eoS[b]; m.emL[b] = emL[b]; m.eoL[b] = eoL[b]; }
                for (int b = 0; b < kLowBands; ++b) { m.coh[0][b] = cEm[b]; m.coh[1][b] = cEo[b]; m.coh[2][b] = cC[b]; m.coh[3][b] = cEp[b]; m.coh[4][b] = cCp[b]; }
                m.e4[0] = eOnMe; m.e4[1] = eOnOth; m.e4[2] = eLoMe; m.e4[3] = eLoOth;
                for (int i = 0; i < 2 * M + 1; ++i) { m.aOn[i] = aOn[(size_t) i]; m.aLo[i] = aLo[(size_t) i]; }
                m.compDb = compDb; m.hpTarget = hpTarget; m.hpMix = hpMixT; m.shiftMs = 1000.0 * shTarget / sr; m.sign = sgnT; m.PiL = PiL; m.PoL = PoL; m.shMk = shMkDb;
                box->publish();
            }
            bool isMaster() const { return role == rMaster; }
            bool isAnchor() const { return kRoles[role].anchor; }
            int clampShift (int s) const { const int r = (int) std::lround (alignRange * 0.001 * sr); return std::clamp (s, -std::min (r, maxShift), std::min (r, maxShift)); }
            void updateGain()
            {
                const double db = (isMaster() ? 0.0 : weightDb + shMkDb + makeupDb) + outDb;
                gainT = db == 0.0 ? 1.0 : std::pow (10.0, db / 20.0);
                const double c = isMaster() ? 0.0 : weightDb + shMkDb, u = (isMaster() ? 0.0 : makeupDb) + outDb;
                coreT = c == 0.0 ? 1.0 : std::pow (10.0, c / 20.0); userT = u == 0.0 ? 1.0 : std::pow (10.0, u / 20.0);
            }

            //------------------------------------------------------------------
            void playhead (long long pos, bool valid)
            {
                if (valid)
                {
                    if (pos != runPos) jumpTo (pos);
                    clockValid = true;
                }
                else clockValid = false;
            }
            void jumpTo (long long pos)
            {
                runPos = pos;
                curTag = pos >= 0 ? (pos >> Fsh) : -(((-pos) + F - 1) >> Fsh);
                idx = (int) (pos - (curTag << Fsh));
                for (int i = 0; i < idx; ++i) { frameBuf[(size_t) i] = 0.0f; scBuf[(size_t) i] = 0.0f; }
            }
            void sidechainIn (const double* sc, int n)
            {
                scBusNow = n > 0;
                if (n > 0) scBusFrame = true;
                scBuf[(size_t) idx] = n <= 0 ? 0.0f : (float) (n == 1 ? sc[0] : 0.5 * (sc[0] + sc[1]));
            }

            //------------------------------------------------------------------
            inline void tick (const double* in, int numIn, double* out)
            {
                const int want = lay.channelsFor (numIn);
                if (want != nch) { nch = want; for (int c = 0; c < MaxCh; ++c) { for (auto& s : bellSt[c]) s.reset(); hpSt1[c].reset(); hpSt2[c].reset(); } resetShape(); }
                double m = 0;
                for (int c = 0; c < nch; ++c) m += in[c];
                m /= lay.count;
                frameBuf[(size_t) idx] = (float) m;

                // delay line: LAT + shift (negative shift = earlier)
                for (int c = 0; c < nch; ++c) dl[c][(size_t) wp] = in[c];
                double y[MaxCh];
                if (xfOn)
                {
                    const int ro = (wp - dOld) & dlMask, rn = (wp - dNew) & dlMask;
                    for (int c = 0; c < nch; ++c) y[c] = dl[c][(size_t) ro] + xf * (dl[c][(size_t) rn] - dl[c][(size_t) ro]);
                    xf += xfStep;
                    if (xf >= 1.0) { xf = 1.0; xfOn = false; dCur = dNew; }
                }
                else
                {
                    const int dT = LAT + shTarget;
                    if (dT != dCur) { dOld = dCur; dNew = dT; xf = 0; xfOn = true; }
                    const int r = (wp - dCur) & dlMask;
                    for (int c = 0; c < nch; ++c) y[c] = dl[c][(size_t) r];
                }
                // the Master's listen key plays every layer as it came in (at the plain latency); its input on the output's clock is measured too
                const bool layer = ! isMaster(), wantRaw = rawT || rawMix > 0.0;
                double dry[MaxCh] = {}, rl = 0, rr = 0;
                if (layer || wantRaw) { const int r = (wp - LAT) & dlMask; for (int c = 0; c < nch; ++c) dry[c] = dl[c][(size_t) r]; foldSides (dry, nch, rl, rr); }
                if (! layer) { double bl, br; foldSides (in, nch, bl, br); busBl[(size_t) idx] = (float) kBus[0].run (bl); busBr[(size_t) idx] = (float) kBus[1].run (br); }
                wp = (wp + 1) & dlMask;

                // polarity
                if (sgn != sgnT) { sgn += sgnT > sgn ? sgnStep : -sgnStep; if (std::abs (sgn - sgnT) < sgnStep) sgn = sgnT; }
                if (sgn != 1.0) for (int c = 0; c < nch; ++c) y[c] *= sgn;

                // sub-block: coefficients
                if (++subN >= subMax) { subN = 0; subBlock(); }

                // low cut
                if (hpLive)
                {
                    for (int c = 0; c < nch; ++c)
                    {
                        double v1, v2;
                        svfTick (hp1, hpSt1[c], y[c], v1, v2);
                        const double h1 = y[c] - hp1.k * v1 - v2;
                        svfTick (hp2, hpSt2[c], h1, v1, v2);
                        const double h2 = h1 - hp2.k * v1 - v2;
                        y[c] += hpMix * (h2 - y[c]);
                    }
                }
                // carve
                for (int b = 0; b < kBands; ++b)
                    if (bellOn[b])
                    {
                        const SvfCoef& cf = bell[b];
                        for (int c = 0; c < nch; ++c)
                        {
                            double v1, v2;
                            svfTick (cf, bellSt[c][b], y[c], v1, v2);
                            y[c] += cf.m1 * v1;
                        }
                    }
                // role shape: the role's band (high-pass, low-pass, bell), then a channel-linked compressor
                if (shOn)
                {
                    const ShapeInfo& si = kShapes[shRole];
                    double pre = 0;
                    for (int c = 0; c < nch; ++c)
                    {
                        double v1, v2, x = y[c];
                        if (si.hpOrder) { svfTick (shHp1, shHpSt1[c], x, v1, v2); x = x - shHp1.k * v1 - v2;
                                          if (si.hpOrder == 4) { svfTick (shHp2, shHpSt2[c], x, v1, v2); x = x - shHp2.k * v1 - v2; } }
                        if (si.lpOrder) { svfTick (shLp1, shLpSt1[c], x, v1, v2); x = v2;
                                          if (si.lpOrder == 4) { svfTick (shLp2, shLpSt2[c], x, v1, v2); x = v2; } }
                        if (shBellOn) { svfTick (shBell, shBellSt[c], x, v1, v2); x += shBell.m1 * v1; }
                        y[c] = x; pre += x * x;
                    }
                    pre /= nch;
                    cEnv += (pre - cEnv) * cDetC;
                    const double over = 10.0 * std::log10 (cEnv + 1e-20) - cThr;   // soft knee, 6 dB wide
                    const double t = over <= -3.0 ? 0.0 : (over < 3.0 ? cSlope * (over + 3.0) * (over + 3.0) / 12.0 : cSlope * over);
                    cGr += (t - cGr) * (t > cGr ? cAttC : cRelC);
                    double post = pre;
                    if (cGr > 1e-9)
                    {
                        const double gg = std::exp (-cGr * 0.11512925464970229);   // ln (10) / 20
                        for (int c = 0; c < nch; ++c) y[c] *= gg;
                        post = pre * gg * gg;
                    }
                    pPre += pre; pPost += post; grMax = std::max (grMax, cGr);
                }
                if (core != coreT) { core += (coreT - core) * gainC; if (std::abs (core - coreT) < 1e-7) core = coreT; }
                if (user != userT) { user += (userT - user) * gainC; if (std::abs (user - userT) < 1e-7) user = userT; }
                if (layer)
                {
                    double ol, orr; if (bypassed) { ol = rl; orr = rr; } else { foldSides (y, nch, ol, orr); ol *= core; orr *= core; }
                    const double a = kRaw[0].run (rl), b = kRaw[1].run (rr), c = kOut[0].run (ol), d = kOut[1].run (orr);
                    four[(size_t) idx] = (float) a; four[(size_t) (F + idx)] = (float) b; four[(size_t) (2 * F + idx)] = (float) c; four[(size_t) (3 * F + idx)] = (float) d;
                    fIn += a * a + b * b; fOut += c * c + d * d;
                }
                else if (chain.busy()) chain.process (y, nch, listenKey && ! offline);
                // gain
                if (gain != gainT) { gain += (gainT - gain) * gainC; if (std::abs (gain - gainT) < 1e-7) gain = gainT; }
                if (gain != 1.0) for (int c = 0; c < nch; ++c) y[c] *= gain;
                if (wantRaw)
                {
                    if (rawT) rawMix = std::min (1.0, rawMix + rawStep); else rawMix = std::max (0.0, rawMix - rawStep);
                    for (int c = 0; c < nch; ++c) y[c] += rawMix * (dry[c] * user - y[c]);
                }

                // layout
                for (int c = 0; c < sk::MaxOut; ++c) out[c] = 0.0;
                if (outMode == sk::OutMode::stereo || outMode == sk::OutMode::binaural)
                {
                    if (nch == 1) { out[0] = out[1] = y[0]; }
                    else if (nch == 2) { out[0] = y[0]; out[1] = y[1]; }
                    else
                    {
                        const double k = 0.70710678;
                        out[0] = y[0] + k * y[2] + k * y[4] + (nch > 6 ? k * y[6] : 0.0);
                        out[1] = y[1] + k * y[2] + k * y[5] + (nch > 6 ? k * y[7] : 0.0);
                    }
                }
                else if (outMode == sk::OutMode::surround51 && nch == 8)
                {
                    for (int c = 0; c < 6; ++c) out[c] = y[c];
                    out[4] += 0.70710678 * y[6]; out[5] += 0.70710678 * y[7];
                }
                else if (nch == 1) { out[0] = out[1] = y[0]; }
                else for (int c = 0; c < nch; ++c) out[c] = y[c];

                ++runPos;
                if (++idx >= F) { completeFrame (curTag); ++curTag; idx = 0; }
            }

            void subBlock()
            {
                // carve gains glide (about 10 ms) towards the frame's targets; exactly 0 dB = skipped
                const double a = 1.0 - std::exp (-(double) subMax / (0.010 * sr));
                for (int b = 0; b < kBands; ++b)
                {
                    const double t = carveApp[b];
                    if (carveCur[b] == t) continue;   // steady: the coefficients (or the skip) stand
                    double c = carveCur[b] + (t - carveCur[b]) * a;
                    if (std::abs (c - t) < 0.002) c = t;
                    carveCur[b] = c;
                    if (c == 0.0) { bellOn[b] = false; for (int ch = 0; ch < MaxCh; ++ch) bellSt[ch][b].reset(); }
                    else { bell[b] = bellCoef (gBell[b], kBellQ, c); bellOn[b] = true; }
                }
                // low cut: crossfaded in and out, the corner glides in log frequency (about 0.2 s)
                const double mixStep = (double) subMax / (0.050 * sr);
                if (hpMix != hpMixT) { hpMix += hpMixT > hpMix ? mixStep : -mixStep; if (std::abs (hpMix - hpMixT) < mixStep) hpMix = hpMixT; }
                if (hpMix > 0.0)
                {
                    if (! hpLive) { hpCur = hpTarget; for (int c = 0; c < MaxCh; ++c) { hpSt1[c].reset(); hpSt2[c].reset(); } }
                    const double ga = 1.0 - std::exp (-(double) subMax / (0.2 * sr));
                    hpCur = std::exp (std::log (hpCur) + (std::log (hpTarget) - std::log (hpCur)) * ga);
                    const double g = std::tan (kPi * std::min (hpCur, 0.45 * sr) / sr);
                    hp1 = hpCoef (g, 0.5412); hp2 = hpCoef (g, 1.3066);
                    hpLive = true;
                }
                else hpLive = false;
                // role shape: the amount glides; a new role waits until the old shape has faded out
                const double tgt = shRole == role ? shAmtT : 0.0;
                if (shAmt != tgt) { shAmt += tgt > shAmt ? shStep : -shStep; if (std::abs (shAmt - tgt) < shStep) shAmt = tgt; shDirty = true; }
                if (shAmt == 0.0)
                {
                    if (shOn) { shOn = false; resetShape(); }
                    if (shRole != role) { shRole = role; shDirty = true; }
                }
                else
                {
                    if (! shOn) { resetShape(); shOn = true; shDirty = true; }
                    if (shDirty) { shapeCoefs(); shDirty = false; }
                }
            }

            //------------------------------------------------------------------
            void completeFrame (long long k)
            {
                // the shape compressor's level loss (1 s, over the frames with sound) and its make-up
                {
                    const double fr = (double) F / sr;
                    if (shOn)
                    {
                        if (pPre > 1e-10 * F) { const double aL = 1 - std::exp (-fr / 1.0); PiL += (pPre - PiL) * aL; PoL += (pPost - PoL) * aL; }
                        shCompLost = PiL > 0 && PoL > 0 ? std::max (0.0, 10.0 * std::log10 (PiL / PoL)) : 0.0;
                    }
                    else { PiL = PoL = 0; shCompLost = 0; }
                    const double mkT = keepLoud && shOn && ! isMaster() ? std::min (6.0, shCompLost * kShapes[shRole].mkShare) : 0.0;
                    if (! shOn) shMkDb = 0.0;   // the shape has faded out (the output gain glides, 20 ms)
                    else { shMkDb += (mkT - shMkDb) * (1 - std::exp (-fr / 0.3)); if (std::abs (shMkDb - mkT) < 1e-4) shMkDb = mkT; }
                    grView = grMax; grMax = 0; pPre = pPost = 0;
                    updateGain();
                }
                myStore.put (k, frameBuf.data());
                scStore.put (k, scBuf.data());
                if (! handle.valid()) handle.claim();
                handle.setMeta (group, isMaster(), F, srHz);
                const double fr = (double) F / sr;
                if (! isMaster())
                {
                    if (lastActive && known) { const double a = fr / std::min (lN += fr, 4.0); lIn += (fIn / F - lIn) * a; lOut += (fOut / F - lOut) * a; }   // this layer's loudness in and out
                    fIn = fOut = 0;
                    handle.publishFour (k, four.data(), F, learned >= 0.6 || holding);
                }
                handle.publish (k, frameBuf.data(), F, clockValid);
                masters.look (handle.index(), group, isMaster() ? fit.heardMask() : 0u);
                rawT = masters.listen && ! isMaster() && ! offline;
                if (isMaster())
                {
                    if (listenKey && ++listenFrames * fr > 60.0) listenKey = false;      // (a window that went away with the key down)
                    busL.put (k, busBl.data()); busR.put (k, busBr.data());
                    const long long a = k - link::kLag; const float* bl = busL.get (a); const float* br = busR.get (a);
                    if (bl != nullptr && br != nullptr) fit.frame (handle.index(), group, srHz, a, bl, br, listenKey || ! clockValid);
                    const bool other = masters.otherMatches;
                    chain.setWant (fit.wanted() && ! other, fit.wantDb, fit.peakRatio, listenKey || (offline && box->mem.valid && box->mem.role == rMaster));
                    handle.setMaster (listenKey && ! offline, matchOn && ! other ? fit.heardMask() : 0u);
                }
                analyse (k - link::kLag, scBusFrame);
                sinceSave += lastActive ? fr : 0.0;
                if ((wasActive && ! lastActive) || sinceSave >= 1.0) remember();
                wasActive = lastActive;
                scBusFrame = scBusNow;
            }

            double smooth01 (double x) const { x = std::clamp (x, 0.0, 1.0); return x * x * (3 - 2 * x); }
            static double gate (double e) { return std::clamp ((10.0 * std::log10 (e + 1e-30) + 80.0) / 10.0, 0.0, 1.0); }
            static double dbp (double e) { return 10.0 * std::log10 (e + 1e-15); }

            void analyse (long long a, bool scBus)
            {
                ++frames;
                const float* me = myStore.get (a);
                if (me == nullptr) { buildView (false); return; }   // just jumped: hold everything

                // the other layers, by registry or sidechain (the same frame tag either way)
                bool complete = true;
                const int nReg = peers.gather (handle.index(), group, srHz, a, clockValid, oth.data(), complete);
                const float* scf = scStore.get (a);
                double scE = 0; if (scf != nullptr) for (int i = 0; i < F; ++i) scE += (double) scf[i] * scf[i];
                scE /= F;
                scLevel = std::max (scE, scLevel * 0.98);   // about 1 s memory
                const bool scSignal = scBus && scLevel > 1e-9;
                int tr = tNone;
                if (! isMaster())
                {
                    if (linkMode == linkSame) tr = nReg > 0 ? tSame : tNone;
                    else if (linkMode == linkSidechain) tr = scSignal ? tSidechain : tNone;
                    else tr = nReg > 0 ? tSame : (scSignal ? tSidechain : tNone);
                }
                if (tr == tSidechain)
                {
                    complete = true;
                    for (int i = 0; i < F; ++i) oth[(size_t) i] = scf != nullptr ? link::Peers::quantise ((double) scf[i] - (scHolds ? (double) me[i] : 0.0)) : 0.0;
                }
                else if (tr == tNone) std::fill (oth.begin(), oth.end(), 0.0);
                transport = tr;
                seenOthers = isMaster() ? nReg : (tr == tSame ? nReg : (tr == tSidechain ? 1 : 0));
                vw.scBus = scBus; vw.scSignal = scSignal;

                // per-sample analysis of the frame
                // (this layer raw, the others, and this layer as heard: shifted and with its polarity)
                double em[kBands] = {}, eo[kBands] = {}, cc[kLowBands] = {}, ep[kLowBands] = {}, cp[kLowBands] = {};
                const long long u0 = a << Fsh;
                const int sh = shTarget;
                const double sg = sgnT;
                const bool layer = ! isMaster();
                for (int i = 0; i < F; ++i)
                {
                    const double x = me[i];
                    hMe[(size_t) hp] = x;
                    if (! layer) { hp = (hp + 1) & (NF - 1); for (int b = 0; b < kFiltBands; ++b) { const double yb = bpMe2[b].run (bpMe[b].run (x)); em[b] += yb * yb; } continue; }
                    const double o = oth[(size_t) i];
                    hOth[(size_t) hp] = o; hp = (hp + 1) & (NF - 1);
                    const double p = sg * (double) myStore.at (u0 + i - sh, Fsh);
                    for (int b = 0; b < kLowBands; ++b)
                    {
                        const double yb = bpMe2[b].run (bpMe[b].run (x)), ob = bpOth2[b].run (bpOth[b].run (o)), pb = bpProc2[b].run (bpProc[b].run (p));
                        em[b] += yb * yb; eo[b] += ob * ob; cc[b] += yb * ob; ep[b] += pb * pb; cp[b] += pb * ob;
                    }
                    for (int b = kLowBands; b < kFiltBands; ++b)
                    {
                        const double yb = bpMe2[b].run (bpMe[b].run (x)), ob = bpOth2[b].run (bpOth[b].run (o));
                        em[b] += yb * yb; eo[b] += ob * ob;
                    }
                    alignTick (x, o);
                }
                for (int b = 0; b < kFiltBands; ++b) { em[b] *= ngInv[b] / F; eo[b] *= ngInv[b] / F; }
                spectrum (layer, em, eo);
                double Em = 0, Eo = 0;
                for (int b = 0; b < kBands; ++b) { Em += em[b]; Eo += eo[b]; }
                const bool active = Em > 1e-10 || (layer && Eo > 1e-10);
                if (layer)
                {   // nobody there now (a solo, a mute, a bounce of this track alone): it keeps what it learned; played live, for ten seconds of sound
                    const double fs = (double) F / sr;
                    if (transport != tNone)
                    {
                        if (letGo && box->mem.valid && box->mem.role == role) { recall(); }
                        letGo = false; aloneFor = 0; holding = false;
                        if (active) { learned += fs; known = true; }
                    }
                    else if (known && ! letGo)
                    {
                        holding = true; if (active) aloneFor += fs;
                        if (! offline && aloneFor > 10.0) { letGo = true; holding = false; known = false; learned = 0; }
                    }
                }
                if (active) ++activeFrames;
                lastActive = active;
                if (! active) { buildView (true); return; }   // silence: hold what was learned
                if (layer && holding) { if (depth == 0.0 || lastDepth != depth) decide(); lastDepth = depth; buildView (true); return; }
                lastDepth = depth;

                // band levels: carve speed (attack / release) and slow (1 s, for loudness and low end)
                static const double att[3] = { 0.008, 0.025, 0.080 }, rel[3] = { 0.120, 0.300, 0.900 };
                const double fr = (double) F / sr;
                const double aA = 1 - std::exp (-fr / att[speed]), aR = 1 - std::exp (-fr / rel[speed]), aL = 1 - std::exp (-fr / 1.0);
                for (int b = 0; b < kBands; ++b)
                {
                    emS[b] += (em[b] - emS[b]) * (em[b] > emS[b] ? aA : aR);
                    eoS[b] += (eo[b] - eoS[b]) * (eo[b] > eoS[b] ? aA : aR);
                    emL[b] += (em[b] - emL[b]) * aL;
                    eoL[b] += (eo[b] - eoL[b]) * aL;
                }
                if (layer)
                {
                    const double l = std::exp (-fr / 2.0);
                    for (int b = 0; b < kLowBands; ++b)
                    {
                        cEm[b] = cEm[b] * l + em[b]; cEo[b] = cEo[b] * l + eo[b]; cC[b] = cC[b] * l + cc[b] / F;
                        cEp[b] = cEp[b] * l + ep[b] / F; cCp[b] = cCp[b] * l + cp[b] / F;
                    }
                    decide();
                    double mE = 0, mEp = 0, mO = 0;
                    for (int b = kMudLo; b <= kMudHi; ++b)
                    {
                        const double hg = hpMixT > 0 ? 1.0 / (1.0 + std::pow (hpTarget / fc[b], 8.0)) : 1.0;
                        mE += em[b]; mO += eo[b]; mEp += em[b] * hg * std::pow (10.0, (carveTgt[b] + shapeB[b] + weightDb) / 10.0);
                    }
                    const double lm = std::exp (-fr / 3.0);
                    mudNum *= lm; mudNumP *= lm; mudDen *= lm;
                    if (mO > 1e-9 && mE > 1e-12)
                    {
                        mudNum += mO * 10.0 * std::log10 ((mE + mO) / mO);
                        mudNumP += mO * 10.0 * std::log10 ((mEp + mO) / mO);
                        mudDen += mO;
                    }
                }
                buildView (true);
            }

            // the upper bands: one complex FFT carries this layer (real part) and the others (imaginary)
            void spectrum (bool layer, double* em, double* eo)
            {
                for (int i = 0; i < NF; ++i)
                {
                    const int j = (hp + i) & (NF - 1), r = rev[(size_t) i];
                    fre[(size_t) r] = hMe[(size_t) j] * win[(size_t) i];
                    fim[(size_t) r] = layer ? hOth[(size_t) j] * win[(size_t) i] : 0.0;
                }
                for (int len = 2; len <= NF; len <<= 1)
                {
                    const int half = len >> 1, step = NF / len;
                    for (int s0 = 0; s0 < NF; s0 += len)
                        for (int k = 0; k < half; ++k)
                        {
                            const double wr = twc[(size_t) (k * step)], wi = tws[(size_t) (k * step)];
                            const int a = s0 + k, c = a + half;
                            const double xr = fre[(size_t) c] * wr - fim[(size_t) c] * wi, xi = fre[(size_t) c] * wi + fim[(size_t) c] * wr;
                            fre[(size_t) c] = fre[(size_t) a] - xr; fim[(size_t) c] = fim[(size_t) a] - xi;
                            fre[(size_t) a] += xr; fim[(size_t) a] += xi;
                        }
                }
                for (int b = kFiltBands; b < kBands; ++b)
                {
                    double pm = 0, po = 0;
                    for (int k = binLo[b]; k <= binHi[b]; ++k)
                    {
                        const double ar = fre[(size_t) k], ai = fim[(size_t) k], br = fre[(size_t) (NF - k)], bi = -fim[(size_t) (NF - k)];
                        const double mr = 0.5 * (ar + br), mi = 0.5 * (ai + bi), orr = 0.5 * (ai - bi), oi = -0.5 * (ar - br);
                        pm += mr * mr + mi * mi; po += orr * orr + oi * oi;
                    }
                    em[b] = pm * fftNorm; eo[b] = layer ? po * fftNorm : 0.0;
                }
            }

            //------------------------------------------------------------------
            // onset envelopes and low band, decimated by D, and their lagged cross-correlations
            inline void alignTick (double x, double o)
            {
                const double hm = hpOnMe.run (x), ho = hpOnOth.run (o);
                envMe += (std::abs (hm) - envMe) * envC; envOth += (std::abs (ho) - envOth) * envC;
                const double lm = lpMe[1].run (lpMe[0].run (x)), lo = lpOth[1].run (lpOth[0].run (o));
                if (++decim < D) return;
                decim = 0;
                // onset = rise of the log envelope (a sound starting from quiet peaks at its very start,
                // however slow its attack), sounds under about -60 dBFS weigh little
                const double lgM = std::log (envMe + 1e-3), lgO = std::log (envOth + 1e-3);
                const double onM = std::max (0.0, lgM - onPrev2Me), onO = std::max (0.0, lgO - onPrev2Oth);
                onPrev2Me = onPrev1Me; onPrev1Me = lgM; onPrev2Oth = onPrev1Oth; onPrev1Oth = lgO;
                const int w = (int) (hN & hMask);
                hOnMe[(size_t) w] = onM; hOnOth[(size_t) w] = onO; hLoMe[(size_t) w] = lm; hLoOth[(size_t) w] = lo;
                ++hN;
                if (hN < 2 * M + 1) return;
                // A[l] = sum me[n - M] * oth[n - M - l], l = -M .. M (peak at l = d when this layer is d late)
                const long long n = hN - 1;
                const int im = (int) ((n - M) & hMask);
                const double om = hOnMe[(size_t) im], lmm = hLoMe[(size_t) im];
                for (int l = -M; l <= M; ++l)
                {
                    const int io = (int) ((n - M - l) & hMask);
                    aOn[(size_t) (l + M)] = aOn[(size_t) (l + M)] * lam + om * hOnOth[(size_t) io];
                    aLo[(size_t) (l + M)] = aLo[(size_t) (l + M)] * lam + lmm * hLoOth[(size_t) io];
                }
                const double oo = hOnOth[(size_t) im], loo = hLoOth[(size_t) im];
                eOnMe = eOnMe * lam + om * om; eOnOth = eOnOth * lam + oo * oo;
                eLoMe = eLoMe * lam + lmm * lmm; eLoOth = eLoOth * lam + loo * loo;
            }

            //------------------------------------------------------------------
            void decide()
            {
                const bool alone = transport == tNone && ! holding;
                // 1 CARVE
                if (depth > 0.0 && ! alone)
                {
                    double tgt[kBands];
                    for (int b = 0; b < kBands; ++b)
                    {
                        const double R = dbp (eoS[b]) - dbp (emS[b]);
                        const double s = smooth01 ((R + 9.0) / 12.0);
                        const double pres = gate (eoS[b]);   // (not this layer's: silent, it keeps the cut ready for its entry)
                        tgt[b] = -depth * maxCut * yieldB[b] * s * pres;
                    }
                    for (int b = 0; b < kBands; ++b) cutDb[b] = tgt[b];
                }
                else for (int b = 0; b < kBands; ++b) cutDb[b] = 0;

                // 2 LOW END
                if (lowEnd == mOff || isAnchor()) hpMixT = 0;
                else if (lowEnd == mManual) { hpTarget = lowCut; hpMixT = 1; }
                else
                {
                    double lowE = 0, lowMax = 0;
                    for (int b = 0; b <= 6; ++b) { lowE += eoL[b]; lowMax = std::max (lowMax, eoL[b]); }
                    if (alone || lowE < 1e-7) hpMixT = 0;
                    else
                    {
                        int ext = 0;
                        for (int b = 0; b <= 6; ++b) if (eoL[b] >= 0.1 * lowMax) ext = b;
                        const double f = std::clamp (fc[ext] * 1.15, kRoles[role].hpLo, kRoles[role].hpHi);
                        if (hpMixT == 0 || std::abs (std::log (f / hpTarget)) > 0.1) hpTarget = f;
                        hpMixT = 1;
                    }
                }

                // 3 ALIGN
                const double ms = 1000.0 * D / sr;
                double rOn[64 + 1]; int best = M; double bestR = -1;
                const double nOn = std::sqrt (eOnMe * eOnOth) + 1e-30;
                for (int l = 0; l <= 2 * M; ++l) { rOn[l] = aOn[(size_t) l] / nOn; if (rOn[l] > bestR) { bestR = rOn[l]; best = l; } }
                double delta = 0;
                if (best > 0 && best < 2 * M)
                {
                    const double d2 = rOn[best - 1] - 2 * rOn[best] + rOn[best + 1];
                    if (d2 < 0) delta = std::clamp (0.5 * (rOn[best - 1] - rOn[best + 1]) / d2, -0.5, 0.5);
                }
                conf = (eOnMe > 1e-14 && eOnOth > 1e-14 && ! alone) ? std::clamp (bestR, 0.0, 1.0) : 0.0;
                lateMs = conf > 0 ? (best - M + delta) * ms : 0.0;
                if (alignMode == mOff) { shTarget = 0; alignState = 0; }
                else if (alignMode == mManual) { shTarget = clampShift ((int) std::lround (alignShiftMs * 0.001 * sr)); alignState = 3; }
                else if (isAnchor()) { shTarget = 0; alignState = 4; }
                else if (conf >= VerdictRules::confMin && bestR - rOn[M] > 0.02)
                {
                    alignOdd = 0;
                    const int want = std::abs (lateMs) < VerdictRules::lateFound ? 0 : clampShift ((int) std::lround (-lateMs * 0.001 * sr));   // under 1 ms: left alone
                    if (std::abs (want - shTarget) > (int) (0.0003 * sr)) shTarget = want;
                    alignState = 2;
                }
                else
                {
                    // the shift stands while nothing better is found; but a layer that was moved into place (it fits better as it is than
                    // where the shift puts it) is let go after a second of such sound
                    if (shTarget != 0 && ! alone && ! holding && nOn > 1e-13)
                    {
                        const int at = std::clamp (M + (int) std::lround (-(double) shTarget / D), 0, 2 * M);
                        double here = 0, there = 0; for (int q = -1; q <= 1; ++q) { here = std::max (here, rOn[std::clamp (M + q, 0, 2 * M)]); there = std::max (there, rOn[std::clamp (at + q, 0, 2 * M)]); }
                        if (std::abs (at - M) > 2 && here > there + 0.02) ++alignOdd; else alignOdd = std::max (0, alignOdd - 1);
                        if (alignOdd * F / sr > 1.0) { shTarget = 0; alignOdd = 0; }
                    }
                    alignState = shTarget != 0 ? 2 : 1;
                }

                // 4 POLARITY (correlation of the low bands at the lag this layer is heard at)
                const int li = std::clamp (M + (int) std::lround (-(double) shTarget / D), 0, 2 * M);
                const double nLo = std::sqrt (eLoMe * eLoOth) + 1e-30;
                const bool loOk = eLoMe > 1e-12 && eLoOth > 1e-12 && std::min (eLoMe, eLoOth) > 0.01 * std::max (eLoMe, eLoOth);
                lowCorrNow = loOk ? aLo[(size_t) li] / nLo : 0.0;
                lowCorrFound = loOk ? aLo[(size_t) std::clamp (best, 0, 2 * M)] / nLo : 0.0;
                if (polMode == mOff) sgnT = 1.0;
                else if (polMode == mManual) sgnT = -1.0;
                else if (isAnchor() || alone || ! loOk) { /* keep */ if (isAnchor()) sgnT = 1.0; }
                else if (lowCorrNow < -0.30) sgnT = -1.0;
                else if (lowCorrNow > -0.10) sgnT = 1.0;

                // 5 WEIGHT: each layer moves by what the Weight tilt (Sub / Body regions up, Impact / Air
                // regions down, or the reverse) does to its own spectrum, less what it does to the whole
                // stack (this layer + the others: the same for every instance), so the stack keeps its loudness
                const double x = (weight - 50.0) / 50.0;
                double Lme = 0, LmeT = 0, Lt = 0, LtT = 0;
                for (int b = 0; b < kBands; ++b)
                {
                    const double t = std::pow (10.0, x * tiltB[b] / 10.0);
                    Lme += emL[b] * kw[b]; LmeT += emL[b] * kw[b] * t;
                    Lt += (emL[b] + eoL[b]) * kw[b]; LtT += (emL[b] + eoL[b]) * kw[b] * t;
                }
                if (x == 0.0 || alone || Lme <= 0 || Lt <= 0) weightDb = 0;
                else weightDb = std::clamp (10.0 * std::log10 (LmeT / Lme) - 10.0 * std::log10 (LtT / Lt), -6.0, 6.0);

                // 6 SAME LOUDNESS: what the carve and the low cut take away comes back in the bands this
                // role owns (and lightly where it is not carved), so the layer keeps its loudness, and the
                // stack gets cleaner, not quieter
                double hpDb[kBands], base[kBands], w[kBands];
                bool anyCut = false;
                for (int b = 0; b < kBands; ++b)
                {
                    hpDb[b] = hpMixT > 0 ? 10.0 * std::log10 (1.0 / (1.0 + std::pow (hpTarget / fc[b], 8.0))) : 0.0;
                    anyCut = anyCut || cutDb[b] != 0.0 || hpDb[b] != 0.0;
                    base[b] = emL[b] * kw[b] * std::pow (10.0, (cutDb[b] + hpDb[b]) / 10.0);
                    w[b] = std::max (0.15, 1.0 - yieldB[b]) * (cutDb[b] > -0.5 && hpDb[b] > -3.0 ? 1.0 : 0.2);
                }
                double want = 0;
                const double mMax = std::min (6.0, maxCut);
                const double ln = std::log (10.0) / 10.0;
                auto f = [&] (double m) { double s = 0; for (int b = 0; b < kBands; ++b) s += base[b] * std::exp (ln * m * w[b]); return s; };
                if (keepLoud && anyCut && Lme > 0)
                {
                    if (f (mMax) <= Lme) want = mMax;
                    else
                    {
                        double lo = 0, hi = mMax;
                        for (int it = 0; it < 16; ++it) { const double mid = 0.5 * (lo + hi); (f (mid) < Lme ? lo : hi) = mid; }
                        want = 0.5 * (lo + hi);
                    }
                }
                const double fr = (double) F / sr;
                compDb += (want - compDb) * (1 - std::exp (-fr / 0.3));
                if (std::abs (compDb - want) < 1e-4) compDb = want;
                for (int b = 0; b < kBands; ++b) carveTgt[b] = cutDb[b] + (keepLoud ? compDb * w[b] : 0.0);
                // the level account: what the carve and the low cut take, what Keep Loudness gives back, what the shape EQ takes
                {
                    const double Lb = f (0.0), Lc = keepLoud ? f (compDb) : Lb;
                    carveLost = anyCut && Lme > 0 && Lb > 0 ? 10.0 * std::log10 (Lme / Lb) : 0.0;
                    carveMade = anyCut && Lb > 0 && Lc > 0 ? 10.0 * std::log10 (Lc / Lb) : 0.0;
                    double Ls = 0, Lsh = 0;
                    for (int b = 0; b < kBands; ++b) { const double e = base[b] * std::exp (ln * (keepLoud ? compDb * w[b] : 0.0)); Ls += e; Lsh += e * std::pow (10.0, shapeB[b] / 10.0); }
                    shapeLost = shAmtT > 0 && Ls > 0 && Lsh > 0 ? 10.0 * std::log10 (Ls / Lsh) : 0.0;
                }
                for (int i = 0; i < kBands; ++i)
                {
                    double g = 0;
                    for (int j = 0; j < kBands; ++j) g += binv[i][j] * carveTgt[j];
                    carveApp[i] = std::clamp (g, -2.0 * maxCut, maxCut);
                }
                updateGain();
            }

            //------------------------------------------------------------------
            void buildView (bool fresh)
            {
                View& v = vw;
                (void) fresh;
                v.role = role; v.group = group; v.link = linkMode; v.transport = transport;
                v.master = isMaster(); v.anchor = isAnchor(); v.registry = handle.valid();
                v.seconds = (double) frames * F / sr; v.activeSeconds = (float) ((double) activeFrames * F / sr);
                v.latency = LAT; ++v.serial;
                const double gDb = weightDb + (isMaster() ? 0.0 : shMkDb + makeupDb);
                double hpG[kBands];   // the low cut and the role shape's EQ (power), for the estimates
                for (int b = 0; b < kBands; ++b) hpG[b] = (hpMixT > 0 ? 1.0 / (1.0 + std::pow (hpTarget / fc[b], 8.0)) : 1.0) * std::pow (10.0, shapeB[b] / 10.0);
                for (int b = 0; b < kBands; ++b)
                {
                    const double ep = emS[b] * std::pow (10.0, (carveTgt[b] + gDb) / 10.0) * hpG[b];   // estimated output
                    v.meDb[b] = (float) dbp (emS[b]); v.othersDb[b] = (float) dbp (eoS[b]);
                    v.sumDb[b] = (float) dbp (isMaster() ? emS[b] : emS[b] + eoS[b]);
                    v.carveDb[b] = (float) carveTgt[b];
                    const double mx = std::max (emS[b], eoS[b]), sm = emS[b] + eoS[b];
                    v.overlap[b] = mx > 1e-14 ? (float) (2.0 * std::min (emS[b], eoS[b]) / sm) : 0.0f;
                    v.buildupDb[b] = mx > 1e-14 ? (float) (10.0 * std::log10 (sm / mx)) : 0.0f;
                    (void) ep;
                }
                // mud: how many dB this layer adds to the others in 150-475 Hz (before / after the carve),
                // averaged over the last seconds where the others are there
                v.mudDb = mudDen > 0 ? (float) (mudNum / mudDen) : 0.0f;
                v.mudPostDb = mudDen > 0 ? (float) (mudNumP / mudDen) : 0.0f;

                // coherence of the low bands, before and as heard
                int worst = -1, worstP = -1; double wl = 0, wpost = 0;
                for (int b = 0; b < kLowBands; ++b)
                {
                    const double e1 = cEm[b], e2 = cEo[b], s = e1 + e2;
                    const bool sig = e1 > 1e-8 && e2 > 1e-8 && std::min (e1, e2) > 0.03 * std::max (e1, e2);
                    v.bandCorr[b] = sig ? (float) (cC[b] / std::sqrt (e1 * e2)) : 0.0f;
                    const double l = sig ? 10.0 * std::log10 (std::max (1e-6, s + 2 * cC[b]) / s) : 0.0;
                    const double sp = cEp[b] + e2;
                    const bool sigP = sig && cEp[b] > 1e-8;
                    const double lp = sigP ? 10.0 * std::log10 (std::max (1e-6, sp + 2 * cCp[b]) / sp) : 0.0;
                    v.bandLossDb[b] = (float) l; v.bandLossPostDb[b] = (float) lp;
                    if (b >= 1 && l < wl) { wl = l; worst = b; }
                    if (b >= 1 && lp < wpost) { wpost = lp; worstP = b; }
                }
                v.cancelBand = wl <= VerdictRules::cancelFound ? worst : worstP;
                if (v.cancelBand < 0)
                {
                    double bp = 0;   // nothing cancels yet: the strongest shared band under 150 Hz (for the found-lag prediction)
                    for (int b = 1; b <= 6; ++b) if (cEm[b] * cEo[b] > bp) { bp = cEm[b] * cEo[b]; v.cancelBand = b; }
                    if (bp < 1e-16) v.cancelBand = -1;
                }
                {
                    const double s2 = eLoMe + eLoOth;
                    v.cancelFoundDb = s2 > 0 ? (float) (10.0 * std::log10 (std::max (1e-6, 1.0 + 2.0 * lowCorrFound * std::sqrt (eLoMe * eLoOth) / s2))) : 0.0f;
                }
                v.cancelRawDb = (float) wl; v.cancelPostDb = (float) wp;
                v.cancelHz = v.cancelBand >= 0 ? (float) fc[v.cancelBand] : 0.0f;
                v.lowCorr = (float) lowCorrNow; v.lowCorrPost = (float) (sgnT * lowCorrNow); v.lowCorrFound = (float) lowCorrFound;

                v.lateMs = (float) lateMs; v.alignConf = (float) conf; v.shiftMs = (float) (1000.0 * shTarget / sr);
                v.alignState = alignState; v.polarity = sgnT < 0 ? -1 : 1;
                v.lowCutHz = hpMixT > 0 ? (float) hpTarget : 0.0f;
                double sub = 0, subP = 0, osub = 0, L = 0, Lo = 0;
                for (int b = 0; b < kBands; ++b)
                {
                    if (b <= kSubTop) { sub += emL[b]; subP += emL[b] * hpG[b]; osub += eoL[b]; }
                    L += emL[b] * kw[b]; Lo += eoL[b] * kw[b];
                }
                v.subDb = (float) dbp (sub); v.subPostDb = (float) dbp (subP * std::pow (10.0, gDb / 10.0)); v.othersSubDb = (float) dbp (osub);
                v.loudDb = (float) dbp (L); v.othersLoudDb = (float) dbp (Lo); v.sumLoudDb = (float) dbp (L + Lo);
                v.compDb = (float) (keepLoud ? compDb : 0.0); v.weightDb = (float) weightDb; v.gainDb = (float) (gDb + outDb);
                for (int b = 0; b < kBands; ++b) v.shapeDb[b] = (float) shapeB[b];
                v.shapeAmount = (float) shAmt; v.shapeGrDb = (float) grView; v.shapeCompLostDb = (float) shCompLost; v.shapeMkDb = (float) shMkDb;
                v.shapeLostDb = (float) shapeLost; v.carveLostDb = (float) carveLost; v.carveMadeDb = (float) carveMade; v.makeupDb = (float) (isMaster() ? 0.0 : makeupDb);
                v.lostDb = isMaster() ? 0.0f : (float) (carveLost + shapeLost + shCompLost);
                v.madeUpDb = isMaster() ? 0.0f : (float) (carveMade + shMkDb + makeupDb);
                v.seen = isMaster() ? seenOthers : 1 + seenOthers;
                v.holding = holding && transport == tNone; v.listening = isMaster() ? listenKey && ! offline : rawMix > 0.0;
                v.masterSeen = ! isMaster() && masters.found >= 0;
                if (isMaster())
                {
                    v.matchReady = fit.wanted();
                    v.matchState = ! matchOn ? mtOff : (masters.otherMatches ? mtOther : fit.state);
                    v.matchDb = (float) chain.matchDb(); v.glueMakeDb = (float) chain.glueDb(); v.glueGrDb = (float) chain.grDb(); v.heldBackDb = (float) chain.heldBack(); v.masterGainDb = (float) chain.totalDb();
                    v.loudInLufs = (float) fit.loudIn; v.loudOutLufs = (float) fit.loudOut;
                    v.busPeakDb = (float) chain.busPeakDb(); v.rawPeakDb = (float) chain.rawPeakDb(); v.outPeakDb = (float) (chain.outPeakDb() + outDb);
                }

                // the other layers, by their status blocks (registry only)
                float stb[link::kStatus];
                double sIn = 0, sOut = 0; int sN = 0;   // the layers' loudness before and after Coven, added as powers
                if (v.masterSeen && link::readStatus (masters.found, stb)) { v.masterHoldsDb = stb[link::sMatchDb]; v.masterGlueDb = stb[link::sGlueTake]; }
                int nl = 0; double bestMud = -1e30, bestCan = -1e30;
                v.mudWith = -1; v.cancelWith = -1;
                if (! isMaster()) { LayerView& me = v.layer[nl++]; selfLayer (me, hpG, gDb); }
                if (transport == tSame || isMaster())
                    for (int j = 0; j < link::kSlots && nl < kMaxLayers; ++j)
                    {
                        if (j == handle.index() || ! peers.present (j) || ! link::readStatus (j, stb)) continue;
                        if ((int) stb[link::sGroup] != group || (int) stb[link::sRole] == rMaster) continue;
                        LayerView& lv = v.layer[nl++];
                        fromStatus (lv, j, stb);
                        if (lv.lossKnown) { sIn += std::pow (10.0, stb[link::sLoudIn] / 10.0); sOut += std::pow (10.0, stb[link::sLoudOut] / 10.0); ++sN; }
                        double m = 0; for (int b = kMudLo; b <= kMudHi; ++b) m += std::pow (10.0, stb[link::sBand0 + b] / 10.0);
                        if (m > bestMud) { bestMud = m; v.mudWith = lv.role; }
                        if (v.cancelBand >= 0 && stb[link::sBand0 + v.cancelBand] > bestCan) { bestCan = stb[link::sBand0 + v.cancelBand]; v.cancelWith = lv.role; }
                    }
                for (int i = nl; i < kMaxLayers; ++i) v.layer[i].valid = false;
                v.nLayers = nl;
                if (! isMaster() && lIn > 1e-12 && lOut > 1e-12 && lN > 0.5) { sIn += lIn; sOut += lOut; ++sN; }
                v.stackLossKnown = sN >= 2 && sIn > 0 && sOut > 0; v.stackLossDb = v.stackLossKnown ? (float) (10.0 * std::log10 (sIn / sOut)) : 0.0f;
                if (isMaster())
                {
                    // the stack's buildup over the layers it sees (estimated outputs)
                    double mud2 = 0, mud2P = 0; int n2 = 0;
                    for (int b = 0; b < kBands; ++b)
                    {
                        double s = 0, mx = 0, sp = 0, mp = 0;
                        for (int i = 0; i < nl; ++i)
                        {
                            const double e = std::pow (10.0, v.layer[i].bandDb[b] / 10.0), ep = std::pow (10.0, v.layer[i].postDb[b] / 10.0);
                            s += e; mx = std::max (mx, e); sp += ep; mp = std::max (mp, ep);
                        }
                        v.buildupDb[b] = mp > 1e-14 ? (float) (10.0 * std::log10 (sp / mp)) : 0.0f;
                        v.overlap[b] = 0;
                        v.othersDb[b] = (float) dbp (sp);
                        if (b >= kMudLo && b <= kMudHi && mx > 1e-9) { mud2 += 10.0 * std::log10 (s / mx); mud2P += 10.0 * std::log10 (sp / mp); ++n2; }
                    }
                    // weighted by the stack's mud-band energy, over the last 3 s of sound
                    double wm = 0; for (int b = kMudLo; b <= kMudHi; ++b) wm += emS[b];
                    if (lastActive && n2 > 0)
                    {
                        const double l = std::exp (-(double) F / sr / 3.0);
                        smNum = smNum * l + wm * mud2 / n2; smNumP = smNumP * l + wm * mud2P / n2; smDen = smDen * l + wm;
                    }
                    v.mudDb = smDen > 0 ? (float) (smNum / smDen) : 0.0f; v.mudPostDb = smDen > 0 ? (float) (smNumP / smDen) : 0.0f;
                }
                v.found = foundBits (v); v.still = stillBits (v);
                if (! isMaster()) { v.layer[0].found = v.found; v.layer[0].still = v.still; }
                publishStatus (v, hpG, gDb);
            }

            void selfLayer (LayerView& lv, const double* hpG, double gDb) const
            {
                lv.valid = true; lv.self = true; lv.slot = handle.index(); lv.role = role;
                for (int b = 0; b < kBands; ++b)
                {
                    lv.bandDb[b] = (float) dbp (emS[b]); lv.carveDb[b] = (float) carveTgt[b];
                    lv.postDb[b] = (float) (dbp (emS[b]) + carveTgt[b] + 10.0 * std::log10 (std::max (hpG[b], 1e-30)) + gDb + outDb);
                }
                lv.shiftMs = vw.shiftMs; lv.lateMs = vw.lateMs; lv.lowCutHz = vw.lowCutHz; lv.loudDb = vw.loudDb; lv.gainDb = vw.gainDb;
                lv.cancelHz = vw.cancelHz; lv.cancelPostDb = vw.cancelPostDb; lv.mudPostDb = vw.mudPostDb; lv.subPostDb = vw.subPostDb;
                lv.othersSubDb = vw.othersSubDb; lv.polarity = vw.polarity; lv.cancelWith = vw.cancelWith;
                lv.cancelFoundDb = vw.cancelFoundDb; lv.lowCorrFound = vw.lowCorrFound;
                lv.lossKnown = lIn > 1e-12 && lOut > 1e-12 && lN > 0.5; lv.lossDb = lv.lossKnown ? (float) (10.0 * std::log10 (lIn / lOut)) : 0.0f;
            }

            static void fromStatus (LayerView& lv, int slot, const float* s)
            {
                lv.valid = true; lv.self = false; lv.slot = slot; lv.role = std::clamp ((int) s[link::sRole], 0, kNumRoles - 1);
                const double hz = s[link::sLowCutHz], gdb = s[link::sGainDb];
                for (int b = 0; b < kBands; ++b)
                {
                    lv.bandDb[b] = s[link::sBand0 + b]; lv.carveDb[b] = s[link::sCarve0 + b];
                    const double hg = hz > 0 ? 1.0 / (1.0 + std::pow (hz / bandCentre (b), 8.0)) : 1.0;
                    lv.postDb[b] = (float) (lv.bandDb[b] + lv.carveDb[b] + 10.0 * std::log10 (hg) + gdb);
                }
                lv.shiftMs = s[link::sShiftMs]; lv.lateMs = s[link::sLateMs]; lv.lowCutHz = (float) hz; lv.loudDb = s[link::sLoudDb];
                lv.gainDb = (float) gdb; lv.cancelHz = s[link::sCancelHz]; lv.cancelPostDb = s[link::sCancelPostDb];
                lv.mudPostDb = s[link::sMudPost]; lv.subPostDb = s[link::sSubPostDb]; lv.othersSubDb = s[link::sOthersSubDb];
                lv.polarity = s[link::sPolarity] < 0 ? -1 : 1; lv.cancelWith = (int) s[link::sCancelWith];
                lv.found = (uint8_t) s[link::sFound]; lv.still = (uint8_t) s[link::sStill];
                lv.cancelFoundDb = s[link::sCancelFoundDb]; lv.lowCorrFound = s[link::sLowCorrFound];
                lv.lossKnown = s[link::sLoudIn] > -119.0f && s[link::sLoudOut] > -119.0f; lv.lossDb = lv.lossKnown ? s[link::sLoudIn] - s[link::sLoudOut] : 0.0f;
            }

            void publishStatus (const View& v, const double*, double)
            {
                if (! handle.valid()) return;
                float s[link::kStatus] = {};
                s[link::sRole] = (float) role; s[link::sGroup] = (float) group; s[link::sTransport] = (float) transport; s[link::sSeen] = (float) v.seen;
                s[link::sShiftMs] = v.shiftMs; s[link::sLateMs] = v.lateMs; s[link::sAlignConf] = v.alignConf; s[link::sPolarity] = (float) v.polarity;
                s[link::sLowCutHz] = v.lowCutHz; s[link::sLoudDb] = v.loudDb; s[link::sGainDb] = v.gainDb; s[link::sLowCorr] = v.lowCorr;
                s[link::sLowCorrPost] = v.lowCorrPost; s[link::sCancelBand] = (float) v.cancelBand; s[link::sCancelRawDb] = v.cancelRawDb;
                s[link::sCancelPostDb] = v.cancelPostDb; s[link::sMudRaw] = v.mudDb; s[link::sMudPost] = v.mudPostDb; s[link::sSubDb] = v.subDb;
                s[link::sSubPostDb] = v.subPostDb; s[link::sFound] = (float) v.found; s[link::sStill] = (float) v.still; s[link::sActive] = v.activeSeconds;
                s[link::sOthersSubDb] = v.othersSubDb; s[link::sCancelWith] = (float) v.cancelWith; s[link::sCancelHz] = v.cancelHz;
                s[link::sCancelFoundDb] = v.cancelFoundDb; s[link::sLowCorrFound] = v.lowCorrFound;
                for (int b = 0; b < kBands; ++b) { s[link::sBand0 + b] = v.meDb[b]; s[link::sCarve0 + b] = v.carveDb[b] + (float) shapeB[b]; }   // the others see the carve and the shape as one curve
                const bool lk = lIn > 1e-12 && lOut > 1e-12 && lN > 0.5;
                s[link::sLoudIn] = lk ? (float) (10.0 * std::log10 (lIn)) : -120.0f; s[link::sLoudOut] = lk ? (float) (10.0 * std::log10 (lOut)) : -120.0f;
                s[link::sMatchDb] = v.masterGainDb; s[link::sGlueTake] = v.glueGrDb;
                handle.publishStatus (s);
            }
        };

        State s_;
        MemoryBox box;
        Capture cap;
        State& st() { return s_; }
    };
}
