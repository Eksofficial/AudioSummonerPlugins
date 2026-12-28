#pragma once

// Glacier's engine: the input rings inside a sound (convolution), one moment of which can be frozen, and the ring is slid up or
// down in pitch by a frequency shifter (or ring modulator) with a feedback loop, the Current. Plain C++, no JUCE.
//
//   input -> convolver (the ice) + frozen moment -> + Current -> shifter / ring -> width, speakers -> duck, distance, mix -> limiter
#include "GlacierConv.h"
#include "GlacierIce.h"
#include "SkCapture.h"
#include "SkMonitor.h"
#include "SkSpatial.h"

namespace glacier
{
    using sk::OutMode;
    using sk::clampd;

    class Dsp
    {
    public:
        static constexpr bool kRestartsInPlace = true;       // the banks are large: no second copy of the engine
        static constexpr double kSoundSeconds = 8.0;
        static constexpr int kSpeakers = 6;                  // L, R, and four round the back
        enum Command { cmdPlay = 0, cmdStop, cmdArmIce, cmdArmSound };

        struct View
        {
            float wet = 0, gr = 0, duck = 0, progress = 0, shiftHz = 0, freeze = 0, moment = 0;
            float iceSeconds = 0;
            int captures = 0, memVersion = 0, iceVersion = 0;
            bool armed = false, recording = false, playing = false, building = false;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            conv.prepare (sr, kSoundSeconds);
            for (int k = 1; k < kIceKinds; ++k) makeIce (k, sr, builtIn[k]);
            slotCap = (int) (kSoundSeconds * sr);
            memAudio_.assign ((size_t) slotCap * 2, 0.0f); memMeta_.assign (6, 0.0f);
            capture.prepare (sr, kSoundSeconds); capture.setTidy (true);
            for (auto& s : speaker) { s.tide.init ((int) (1.05 * sr)); }
            for (auto& a : wideAp) a.init ((int) (0.03 * sr));
            wideAp[0].init ((int) (0.0119 * sr)); wideAp[1].init ((int) (0.0071 * sr));
            for (int i = 0; i < 4; ++i) { static const double ms[4] = { 17.3, 21.1, 27.7, 31.9 }; rearAp[i].init ((int) (ms[i] * 0.001 * sr)); }
            padWin.resize (kN2); for (int i = 0; i < kN2; ++i) padWin[(size_t) i] = (float) (0.5 - 0.5 * std::cos (sk::twoPi * i / kN2));
            padOla.assign (kN2, cf()); padZ.assign (kN2, cf()); padMag.assign (kN2 / 2 + 1, 0.0f); padFft.init (kN2);
            spatial.prepare (sr); limiter.prepare (sr);
            havePar = false; ran = false; iceOk = false;
            reset();
        }

        void reset()
        {
            conv.clear();
            for (auto& s : speaker) { s.tide.clear(); s.hil.reset(); s.phase = 0; s.aa.reset(); s.lp = s.hpS = 0; s.back = 0; }
            for (auto& a : wideAp) a.clear();
            for (auto& a : rearAp) a.clear();
            std::fill (padOla.begin(), padOla.end(), cf()); padPos = 0; padAt = -1.0; padLevel = 0; freezeGain = 0; drift = 0; driftTo = 0; driftLeft = 0;
            rng.seed (seed + 11u);
            spatial.reset(); limiter.reset(); duckEnv = 0; wetEnv = 0; duckNow = 1; ringEnv = 0; playPos = -1; tick = 0;
            distLp[0] = distLp[1] = distLp[2] = distLp[3] = distLp[4] = distLp[5] = 0;
            if (build != bIdle) dirty = true;       // a change half built is built again
            build = bIdle; ran = false; snap = true;
        }
        void restart() { reset(); }

        void regenerate (unsigned int s) { seed = s; rng.seed (s + 11u); }
        int getLatencySamples() const { return kB1 + limiter.latency(); }
        void setTransport (double, double, bool) {}
        void setOutput (OutMode m, double lfe) { if (m != spatial.mode()) { spatial.setMode (m); placeSpeakers(); } spatial.setLfe (lfe); }

        void setParams (const float* p)
        {
            if (havePar && std::equal (p, p + kNumParams, par)) return;
            const bool first = ! havePar;
            std::copy (p, p + kNumParams, par); havePar = true;
            if (first) { placeSpeakers(); snap = true; }
            static const int iceParams[6] = { pIce, pStart, pLength, pStretch, pReverse, pMelt };
            bool changed = first || ! iceOk;
            for (int i = 0; i < 6; ++i) changed |= p[iceParams[i]] != built[i];
            if (changed) dirty = true;
            const double range = p[pRange] < 0.5f ? 20.0 : p[pRange] < 1.5f ? 200.0 : 2000.0;
            ringMode = p[pMode] > 0.5f;
            hzT = p[pShift] * 0.01 * range;
            split = p[pSplit] * 0.01;
            current = p[pCurrent] * 0.01;
            tideT = p[pTide] * 0.001 * sr;
            toneC = 1.0 - sk::lpCoef (p[pTone], sr);
            cutC = 1.0 - sk::lpCoef (p[pLowCut], sr);
            width = p[pWidth] * 0.01;
            const double m = p[pMix] * 0.01;
            dryT = std::min (1.0, 2.0 * (1.0 - m)); wetT = std::min (1.0, 2.0 * m) * sk::distanceGain (p[pDistance], 12.0, 0.8);
            distC = p[pDistance] > 0.05f ? 1.0 - sk::lpCoef (sk::airCutoff (p[pDistance]), sr) : 1.0;
            duckAmt = p[pDuck];
            outT = sk::dbToLin (p[pOutput]);
            limiter.setCeiling (sk::dbToLin (p[pCeiling]));
        }

        // ---- the kit's memory: slot 0 the ice ("Your sound"), slot 1 a sound to send in with Play
        int memSlots() const { return 2; }
        int memSlotCap() const { return slotCap; }
        std::vector<float>& memAudio() { return memAudio_; }
        std::vector<float>& memMeta() { return memMeta_; }
        const std::vector<float>& memAudio() const { return memAudio_; }
        const std::vector<float>& memMeta() const { return memMeta_; }
        void memorySwapped() { playPos = -1; ++memVersion; if (ran && build != bIdle && buildKind == iceYours) build = bIdle; dirty = true; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void command (int c)
        {
            if (c == cmdPlay) playPos = memMeta_[3] > 0.0f ? 0 : -1;
            else if (c == cmdStop) playPos = -1;
            else if (c == cmdArmIce || c == cmdArmSound)
            {
                if (! capture.armed && ! capture.recording) armSlot = c == cmdArmIce ? 0 : 1;
                capture.toggle();
            }
        }

        void fillView (View& v) const
        {
            v.wet = (float) wetEnv; v.gr = (float) (-20.0 * std::log10 (std::max (1.0e-4, limiter.gainReduction()))); v.duck = (float) (-20.0 * std::log10 (std::max (1.0e-3, duckNow)));
            v.shiftHz = (float) hz; v.freeze = (float) freezeGain; v.moment = (float) momentNow; v.progress = capture.progress();
            v.iceSeconds = (float) (conv.current().len / sr); v.iceVersion = iceVersion;
            v.captures = capture.captures; v.memVersion = memVersion; v.armed = capture.armed; v.recording = capture.recording; v.playing = playPos >= 0;
            v.building = dirty || build != bIdle || conv.fading();
        }

        //======================================================================
        void process (double inL, double inR, double* out)
        {
            if (capture.process (0.5 * (inL + inR), captureAllowed, memAudio_.data() + (size_t) armSlot * (size_t) slotCap, memMeta_.data() + armSlot * 3, slotCap))
            { ++memVersion; if (armSlot == 0) { if (build != bIdle && buildKind == iceYours) build = bIdle; dirty = true; } }
            if (playPos >= 0)
            {
                const double s = memAudio_[(size_t) slotCap + (size_t) playPos]; inL += s; inR += s;
                if (++playPos >= std::min (slotCap, (int) memMeta_[3])) playPos = -1;
            }

            if (! ran) { if (dirty && havePar) buildAll(); ran = true; }
            if ((tick & (kB1 - 1)) == 0) control();
            ++tick;

            const cf y = conv.process ((float) inL, (float) inR);
            double wl = y.real(), wr = y.imag();

            // ---- the frozen moment
            const double ft = par[pFreeze] > 0.5f ? 1.0 : 0.0;
            freezeGain += (ft - freezeGain) * fadeC;
            ringEnv = std::max (std::max (std::abs (wl), std::abs (wr)), ringEnv * ringRel);
            if (ft > 0.5) padLevel = std::max (padLevel, std::max (0.024, ringEnv * 0.17)); else if (freezeGain < 1.0e-4) padLevel = 0;
            if (freezeGain > 1.0e-4)
            {
                if ((padPos & (kN2 / 4 - 1)) == 0) padFrame();
                cf& o = padOla[(size_t) padPos];
                wl += o.real() * padLevel * freezeGain; wr += o.imag() * padLevel * freezeGain;
                o = cf();
                padPos = (padPos + 1) & (kN2 - 1);
            }
            else freezeGain = ft > 0.5 ? freezeGain : 0.0;

            // ---- the shifter and the Current
            hz += (hzT - hz) * slewC; if (std::abs (hzT - hz) < 1.0e-4) hz = hzT;
            tide += (tideT - tide) * tideC;
            cur += (current - cur) * slewC;
            const double feedL = slide (speaker[0], wl, hz), feedR = slide (speaker[1], wr, hz * (1.0 - split));
            double s[kSpeakers] = { feedL, feedR, 0, 0, 0, 0 };
            const bool round = spatial.mode() != OutMode::stereo;
            if (round)
            {
                const double sl = wl + speaker[0].back, sr_ = wr + speaker[1].back;
                for (int i = 0; i < 4; ++i)
                {
                    static const double k[4] = { 0.5, 1.5, -0.25, 0.75 };     // each rear speaker's own share of Split
                    s[2 + i] = shiftOnly (speaker[2 + i], rearAp[i].process (i % 2 == 0 ? sl : sr_, 0.5), hz * (1.0 - split * k[i]));
                }
            }

            // ---- width: the right side gets a short smear of its own, the middle comes down
            const double al = wideAp[0].process (s[0], 0.5), ar = wideAp[1].process (s[1], 0.5);
            s[0] += (al - s[0]) * width * 0.5; s[1] += (ar - s[1]) * width;
            {
                const double mid = 0.5 * (s[0] + s[1]), side = 0.5 * (s[0] - s[1]) * (1.0 + 0.6 * width);
                s[0] = mid + side; s[1] = mid - side;
            }

            // ---- out
            const double da = std::max (std::abs (inL), std::abs (inR));
            duckEnv += (da - duckEnv) * (da > duckEnv ? duckUp : duckDn);
            wetNow += (wetT - wetNow) * slewC; dryNow += (dryT - dryNow) * slewC; outNow += (outT - outNow) * slewC;
            const double wg = wetNow * duckNow;
            sk::Bus bus; spatial.begin (bus);
            double wpk = 0.0;
            const int n = ! round ? 2 : spatial.mode() == OutMode::surround71 || spatial.mode() == OutMode::binaural ? 6 : 4;
            const double level = n == 2 ? 1.0 : n == 4 ? 0.75 : 0.65;
            for (int i = 0; i < n; ++i)
            {
                distLp[i] += (s[i] * wg * level - distLp[i]) * distC;
                wpk = std::max (wpk, std::abs (distLp[i]));
                bus.add (distLp[i], pan[i]);
            }
            wetEnv = std::max (wpk, wetEnv * 0.9997);
            double o[sk::MaxOut] = {};
            spatial.render (bus, o);
            // the dry, in time with the ring
            const double dl = dryL[dryPos], dr = dryR[dryPos];
            dryL[dryPos] = inL; dryR[dryPos] = inR; dryPos = (dryPos + 1) % kB1;
            o[0] += dl * dryNow; o[1] += dr * dryNow;
            for (int c = 0; c < sk::MaxOut; ++c) o[c] *= outNow;
            limiter.process (o, sk::MaxOut);
            for (int c = 0; c < sk::MaxOut; ++c) out[c] = o[c];
        }

    private:
        struct Speaker
        {
            sk::Ring tide; sk::mon::Hilbert90 hil; sk::Biquad aa; double phase = 0, lp = 0, hpS = 0, back = 0;
        };

        double shiftOnly (Speaker& s, double x, double f)
        {
            const double amt = std::min (1.0, std::abs (f) * 2.0);      // nothing to do near 0 Hz: the sound goes through as it is
            if (amt < 1.0e-6) return x;
            s.phase += f / sr; s.phase -= std::floor (s.phase);
            double y;
            if (ringMode) y = x * sk::sin01 (s.phase + 0.25) * 1.414;
            else
            {
                const double in = f > 0.0 ? s.aa.process (x) : x;
                const double i = s.hil.run (0, in), q = s.hil.run (1, in);
                y = i * sk::sin01 (s.phase + 0.25) - q * sk::sin01 (s.phase);
            }
            return x + (y - x) * amt;
        }

        // one side: the ring plus what has come round, slid, and sent round again
        double slide (Speaker& s, double x, double f)
        {
            double y = shiftOnly (s, x + s.back, f);
            s.tide.push (y);
            if (cur > 1.0e-5)
            {
                const double r = s.tide.read (std::max (1.0, tide));
                s.lp += (r - s.lp) * toneC;
                s.hpS += (s.lp - s.hpS) * cutC;
                s.back = (s.lp - s.hpS) * cur * (ringMode ? 0.7 : 1.0);
                if (std::abs (s.back) < 1.0e-12) s.back = 0;
            }
            else s.back = 0;
            return y;
        }

        void placeSpeakers()
        {
            static const double az[kSpeakers] = { -30, 30, -90, 90, -145, 145 };
            const bool r71 = spatial.mode() == OutMode::surround71 || spatial.mode() == OutMode::binaural;
            for (int i = 0; i < kSpeakers; ++i)
            {
                double a = az[i];
                if (! r71 && i >= 2) a = i == 2 ? -110 : 110;
                spatial.place (pan[i], a * sk::pi / 180.0, 0.0, i % 2 == 0 ? 1.0 : 0.0, i % 2 == 0 ? 0.0 : 1.0);
            }
        }

        void control()
        {
            const double k = snap ? 1.0 : 0.0;
            fadeC = 1.0 - std::exp (-1.0 / (0.03 * sr));
            slewC = 1.0 - std::exp (-1.0 / (0.02 * sr)); tideC = 1.0 - std::exp (-1.0 / (0.25 * sr));
            ringRel = std::exp (-1.0 / (0.4 * sr));
            duckUp = 1.0 - std::exp (-1.0 / (0.004 * sr)); duckDn = 1.0 - std::exp (-1.0 / (0.16 * sr));
            if (k > 0) { hz = hzT; tide = tideT; cur = current; wetNow = wetT; dryNow = dryT; outNow = outT; snap = false; }
            const double over = clampd ((20.0 * std::log10 (duckEnv + 1.0e-6) + 42.0) / 26.0, 0.0, 1.0);
            duckNow += (sk::dbToLin (-duckAmt * over) - duckNow) * (1.0 - std::exp (-(double) kB1 / (0.01 * sr)));
            for (auto& s : speaker) s.aa.lowpass (sr, std::min (0.45 * sr, 0.49 * sr - std::abs (hz) * (1.0 + 2.0 * split)));
            buildStep();
        }

        // ---- the ice: rendered from its source into the spare bank, a little each block
        struct Plan { const float* src = nullptr; int srcLen = 0, from = 0, span = 0, out = 0; double stretch = 1, melt = 0; bool reverse = false; };

        bool makePlan (Plan& q)
        {
            int kind = (int) std::lround (par[pIce]);
            if (kind == iceYours && memMeta_[0] > 32.0f) { q.src = memAudio_.data(); q.srcLen = std::min (slotCap, (int) memMeta_[0]); }
            else
            {
                if (kind == iceYours) kind = iceGlass;
                q.src = builtIn[kind].data(); q.srcLen = (int) builtIn[kind].size();
            }
            buildKind = (int) std::lround (par[pIce]);
            q.from = std::min (q.srcLen - 32, (int) (par[pStart] * 0.01 * q.srcLen));
            q.span = std::max (32, std::min (q.srcLen - q.from, (int) (par[pLength] * 0.01 * q.srcLen)));
            q.stretch = par[pStretch] * 0.01;
            q.out = std::max (32, std::min (conv.maxLength(), (int) (q.span * q.stretch)));
            q.melt = par[pMelt] * 0.01;
            q.reverse = par[pReverse] > 0.5f;
            static const int iceParams[6] = { pIce, pStart, pLength, pStretch, pReverse, pMelt };
            for (int i = 0; i < 6; ++i) built[i] = par[iceParams[i]];
            dirty = false; iceOk = true;
            return true;
        }

        void renderIce (Bank& b, int upTo)
        {
            const double step = 1.0 / plan.stretch, fadeIn = 0.001 * sr, fadeOut = std::min (0.02 * sr, plan.out * 0.25);
            const int taps = step > 1.5 ? (int) std::ceil (step) : 1;
            for (; rendered < std::min (upTo, plan.out); ++rendered)
            {
                const int i = rendered, u = plan.reverse ? plan.out - 1 - i : i;
                double v = 0;
                for (int t = 0; t < taps; ++t)
                {
                    const double at = std::min ((double) (plan.span - 1), (u + (double) t / taps) * step);
                    const int a = plan.from + (int) at; const double f = at - std::floor (at);
                    v += plan.src[a] + (plan.src[std::min (plan.srcLen - 1, a + 1)] - plan.src[a]) * f;
                }
                v /= taps;
                double env = std::min (1.0, (i + 1) / fadeIn) * std::min (1.0, (plan.out - i) / fadeOut);
                if (plan.melt > 0.001) env *= std::exp (-plan.melt * 8.0 * i / plan.out);
                v *= env;
                b.ir[(size_t) i] = (float) v;
                energy += v * v;
            }
        }

        void finishIce (Bank& b) { b.gain = (float) (0.8 / std::sqrt (energy + 1.0e-9)); ++iceVersion; padAt = -1.0; }

        void buildAll()
        {
            Bank* b = conv.spare(); if (b == nullptr) return;
            makePlan (plan); Convolver::layout (*b, plan.out);
            rendered = 0; energy = 0; renderIce (*b, plan.out);
            for (int p = 0; p < b->headParts + b->tailParts; ++p) conv.transform (*b, p);
            finishIce (*b); conv.swapNow(); build = bIdle;
        }

        void buildStep()
        {
            if (build == bIdle)
            {
                if (! dirty || conv.spare() == nullptr) return;
                makePlan (plan); Convolver::layout (*conv.spare(), plan.out);
                rendered = 0; energy = 0; part = 0; build = bRender;
                return;
            }
            Bank* b = conv.spare(); if (b == nullptr) return;
            if (build == bRender) { renderIce (*b, rendered + 8192); if (rendered >= plan.out) build = bTransform; }
            else
            {
                for (int k = 0; k < 3 && part < b->headParts + b->tailParts; ++k) conv.transform (*b, part++);
                if (part >= b->headParts + b->tailParts) { finishIce (*b); conv.swapIn(); build = bIdle; }
            }
        }

        // ---- Freeze: the spectrum of one moment, played again and again with new phases
        void padFrame()
        {
            const Bank& b = conv.current();
            if (--driftLeft <= 0) { driftTo = rng.bip(); driftLeft = (int) (1.5 * sr / (kN2 / 4)); }
            drift += (driftTo - drift) * 0.04;
            momentNow = clampd (par[pMoment] * 0.01 + drift * par[pDrift] * 0.005, 0.0, 1.0);
            const int at = (int) (momentNow * std::max (0, b.len - kN2));
            if (at != (int) padAt)
            {
                padAt = at;
                for (int i = 0; i < kN2; ++i) padZ[(size_t) i] = cf (at + i < b.len ? b.ir[(size_t) (at + i)] * padWin[(size_t) i] : 0.0f, 0.0f);
                padFft.run (padZ.data(), false);
                double e = 0;
                for (int k = 0; k <= kN2 / 2; ++k) { padMag[(size_t) k] = k < 3 ? 0.0f : std::abs (padZ[(size_t) k]); e += (double) padMag[(size_t) k] * padMag[(size_t) k]; }
                const float norm = e > 1.0e-12 ? (float) (1.0 / std::sqrt (e * 2.0) / std::sqrt (1.5)) : 0.0f;
                for (auto& m : padMag) m *= norm;
            }
            std::fill (padZ.begin(), padZ.end(), cf());
            for (int k = 3; k < kN2 / 2; ++k)
            {
                const float m = padMag[(size_t) k]; if (m <= 0) continue;
                const double p1 = rng.uni(), p2 = rng.uni();
                const float ar = m * (float) sk::sin01 (p1 + 0.25), ai = m * (float) sk::sin01 (p1), br = m * (float) sk::sin01 (p2 + 0.25), bi = m * (float) sk::sin01 (p2);
                padZ[(size_t) k] = cf (ar - bi, ai + br);                  // A + jB
                padZ[(size_t) (kN2 - k)] = cf (ar + bi, br - ai);          // conj (A) + j conj (B)
            }
            padFft.run (padZ.data(), true);
            for (int i = 0; i < kN2; ++i) padOla[(size_t) ((padPos + i) & (kN2 - 1))] += padZ[(size_t) i] * padWin[(size_t) i];
        }

        enum { bIdle = 0, bRender, bTransform };

        double sr = 48000;
        float par[kNumParams] = {}; bool havePar = false, ran = false, dirty = true, iceOk = false, snap = true;
        float built[6] = {};
        Convolver conv;
        std::vector<float> builtIn[kIceKinds];
        Plan plan; int build = bIdle, buildKind = 0, rendered = 0, part = 0, iceVersion = 0; double energy = 0;
        Speaker speaker[kSpeakers]; sk::Allpass wideAp[2], rearAp[4]; sk::Pan pan[kSpeakers];
        double hz = 0, hzT = 0, split = 0, current = 0, cur = 0, tide = 100, tideT = 100, toneC = 1, cutC = 0, width = 0; bool ringMode = false;
        double fadeC = 0.001, slewC = 0.001, tideC = 0.0001, ringRel = 0.999, duckUp = 0.01, duckDn = 0.001;
        double dryT = 1, wetT = 1, outT = 1, dryNow = 1, wetNow = 1, outNow = 1, distC = 1, duckAmt = 0, duckEnv = 0, duckNow = 1, wetEnv = 0, distLp[kSpeakers] = {};
        double freezeGain = 0, padLevel = 0, ringEnv = 0, drift = 0, driftTo = 0, momentNow = 0, padAt = -1; int padPos = 0, driftLeft = 0;
        std::vector<float> padWin, padMag; std::vector<cf> padOla, padZ; Fft padFft;
        double dryL[kB1] = {}, dryR[kB1] = {}; int dryPos = 0; long long tick = 0;
        sk::Rng rng; unsigned int seed = 1;
        sk::Spatial spatial; sk::Limiter limiter; sk::Capture capture; int armSlot = 0;
        std::vector<float> memAudio_, memMeta_; int slotCap = 0, memVersion = 0, playPos = -1; bool captureAllowed = false;
    };
}
