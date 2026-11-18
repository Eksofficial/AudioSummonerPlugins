#pragma once

// Augur DSP: one recording of an ambience becomes an ambience that never loops. Plain C++, no JUCE.
//
//   Listen   - ARM INPUT (or a dropped file) puts up to 45 s of an ambience in memory slot 0.
//   Find     - 10 ms frames of level; the quiet "bed" is the running floor (a one-second minimum, smoothed);
//              an EVENT is a stretch that rises Sensitivity dB above the floor (a bird, a knock, a drip), with a
//              20 ms lead-in and a natural tail. Up to 64 events are kept (the strongest). Each gets a length,
//              a brightness (zero crossings) and a rarity (how few events share its length and brightness).
//   Bed      - the recording with every event replaced by a clean stretch of the bed from beside it (equal-power
//              crossfades; a soft gate where no clean stretch exists). Played without end: two read heads that
//              crossfade to a random place every Shuffle seconds, never near where they were; Width reads the
//              right side a little later than the left.
//   Director - events are placed by rules: Rate (per minute), Regularity (random to clockwork), Rarity (events
//              as often as recorded, to every kind equally often), never the same event twice in a short run.
//              Each placed event varies by Spread (pitch up to about 2 semitones, level, place) and sounds up to
//              Distance away (duller and quieter).
//   Output   - Dry + bed x Bed + events x Events, Output, a look-ahead limiter at the Ceiling.
// The seed (regenerate) decides the order and timing; the same seed repeats exactly.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "AugurParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace aug
{
    constexpr int kMaxEv = 64, kVoices = 6, kMaxLog = 256, kCtl = 64, kCand = 512;
    constexpr double kMaxSeconds = 45.0;

    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;

        struct View
        {
            bool armed = false, recording = false, hasSound = false, analysing = false;
            int captures = 0, memVersion = 0, nEvents = 0, lastPicked = -1, played = 0;
            float recProgress = 0.0f, seconds = 0.0f, bed = 0.0f, events = 0.0f;
            std::array<float, kMaxEv> bright {}, len {}, rarity {}, flash {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            bed.assign ((size_t) cap, 0.0f);
            hop = std::max (64, (int) std::lround (0.01 * sr));
            maxFrames = cap / hop + 2;
            frameE.assign ((size_t) maxFrames, 0.0f); floorE.assign ((size_t) maxFrames, 0.0f); tmpE.assign ((size_t) maxFrames, 0.0f);
            isEv.assign ((size_t) maxFrames, 0);
            capture.prepare (sr, kMaxSeconds);
            limiter.prepare (sr);
            cOut = sk::timeCoef (0.010, sr);
            reset();
        }

        void reset()
        {
            capture.reset();
            limiter.reset();
            rng.seed (seedV * 2654435761u + 31u);
            for (auto& v : voices) v.on = false;
            for (auto& f : evFlash) f = 0.0f;
            heads[0] = heads[1] = Head {}; cur = 0; xfading = false; xfT = 0.0; xfLen = 1; segLeft = 0;
            nextT = -1; hist.fill (-1); histN = 0; logN = 0; played = 0; lastPicked = -1;
            ctl = 0; senseQuiet = 0; analysedVersion = -1; phase = 0; ready = false;
            outG = tOut; vBed = vEv = 0.0;
            if (mMeta.size() >= 3 && mMeta[0] >= 512.0f) startAnalysis (true);   // a sound restored with the session
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode, double) {}

        void regenerate (unsigned int seed)
        {
            seedV = seed; rng.seed (seed * 2654435761u + 31u);
            nextT = -1; hist.fill (-1); histN = 0;
        }

        void command (int c)
        {
            if (c == cmdArm) capture.toggle();
            else if (c == cmdOmen) forceOmen = true;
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
            ++memVersion;
        }

        void setParams (const float* v) { for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i]; applied = false; }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            ++sampleCount;
            if (! applied) applyParams();
            if (--ctl <= 0) { ctl = kCtl; control(); }

            const double live = 0.5 * (inL + inR);
            if ((capture.armed || capture.recording) && capture.process (live, captureAllowed, mAudio.data(), mMeta.data(), cap))
                ++memVersion;

            double bl = 0.0, br = 0.0;
            if (ready && N > 0) bedSample (bl, br);

            // the director
            double el = 0.0, er = 0.0;
            if (ready && nEv > 0)
            {
                if (nextT < 0) schedule (true);
                if (forceOmen) { forceOmen = false; spawn(); }
                else if (rateHz > 0.0 && --nextT <= 0) { spawn(); schedule (false); }
            }
            for (auto& v : voices)
            {
                if (! v.on) continue;
                const int i0 = (int) v.pos;
                if (i0 + 1 >= v.end || i0 >= cap - 1) { v.on = false; continue; }
                const double fr = v.pos - i0;
                double y = (double) mAudio[(size_t) i0] * (1.0 - fr) + (double) mAudio[(size_t) i0 + 1] * fr;
                v.lp += (y - v.lp) * v.lpc; y = v.lp;
                const double t = v.pos - v.start, rem = (double) v.end - v.pos;
                double env = 1.0;
                if (t < v.fadeIn) env = t / v.fadeIn;
                if (rem < v.fadeOut) env = std::min (env, rem / v.fadeOut);
                y *= env * v.gain;
                el += y * v.gl; er += y * v.gr;
                v.pos += v.inc;
            }

            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { (inL * dryAmt + bl * bedG + el * evG) * outG, (inR * dryAmt + br * bedG + er * evG) * outG };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
            vBed += (std::min (1.0, std::abs (bl) * bedG * 6.0) - vBed) * 0.0008;
            vEv += (std::min (1.0, std::abs (el) * evG * 6.0) - vEv) * 0.002;
        }

        void fillView (View& v) const
        {
            v.armed = capture.armed; v.recording = capture.recording; v.hasSound = ready; v.analysing = phase != 0;
            v.captures = capture.captures; v.memVersion = memVersion; v.nEvents = nEv; v.lastPicked = lastPicked; v.played = played;
            v.recProgress = capture.progress(); v.seconds = (float) ((double) N / sr);
            v.bed = (float) vBed; v.events = (float) vEv;
            for (int i = 0; i < kMaxEv; ++i)
            {
                v.bright[(size_t) i] = i < nEv ? evs[(size_t) i].bright : 0.0f;
                v.len[(size_t) i] = i < nEv ? evs[(size_t) i].len : 0.0f;
                v.rarity[(size_t) i] = i < nEv ? evs[(size_t) i].rs : 0.0f;
                v.flash[(size_t) i] = evFlash[(size_t) i];
            }
        }

        // tests
        int eventCount() const { return nEv; }
        int eventStart (int i) const { return evs[(size_t) i].s; }
        int eventEnd (int i) const { return evs[(size_t) i].e; }
        float eventBright (int i) const { return evs[(size_t) i].bright; }
        const std::vector<float>& bedBuffer() const { return bed; }
        int bedLength() const { return N; }
        bool isReady() const { return ready; }
        int playedCount() const { return played; }
        int spawnTime (int i) const { return spawnLog[(size_t) i]; }
        int pickOf (int i) const { return pickLog[(size_t) i]; }
        int logCount() const { return std::min (logN, kMaxLog); }

    private:
        struct Event { int s = 0, e = 0; float peak = 0, len = 0, bright = 0, rs = 1; };
        struct Cand { int fs, fe; float peak; };
        struct Head { int pos = 0; };
        struct Voice { bool on = false; double pos = 0, inc = 1, gain = 1, gl = 1, gr = 1, lp = 0, lpc = 1, fadeIn = 1, fadeOut = 1, start = 0; int end = 0; };

        void applyParams()
        {
            applied = true;
            rateHz = prm[pRate] / 60.0; regular = prm[pRegular] * 0.01; rarityP = prm[pRarity] * 0.01;
            spread = prm[pSpread] * 0.01; distance = prm[pDistance] * 0.01;
            evG = sk::dbToLin (prm[pEvents]); bedG = sk::dbToLin (prm[pBed]);
            width = prm[pWidth] * 0.01; shuffle = prm[pShuffle];
            dryAmt = prm[pDry] * 0.01; tOut = sk::dbToLin (prm[pOutput]);
            limiter.setCeiling (sk::dbToLin (prm[pCeiling]));
        }

        void control()
        {
            for (auto& f : evFlash) f *= 0.93f;
            if (memVersion != analysedVersion) startAnalysis (true);
            else if (ready && phase == 0 && std::abs (prm[pSense] - senseApplied) > 0.01f)
            {
                if (++senseQuiet > (int) (0.3 * sr / kCtl)) startAnalysis (false);
            }
            else senseQuiet = 0;
            if (phase == 1) stepEnergies();
            if (phase == 2) { detect(); buildBed(); phase = 0; ready = true; }
        }

        void startAnalysis (bool full)
        {
            analysedVersion = memVersion; senseApplied = prm[pSense]; senseQuiet = 0;
            const int len = mMeta.size() >= 3 ? (int) mMeta[0] : 0;
            N = std::max (0, std::min (len, cap));
            if (N < (int) (0.5 * sr)) { ready = false; nEv = 0; phase = 0; N = 0; return; }
            nFrames = std::min (maxFrames - 1, N / hop);
            if (full) { ready = false; phase = 1; fi = 0; nEv = 0; heads[0].pos = rng.below (N); cur = 0; xfading = false; segLeft = 0; for (auto& v : voices) v.on = false; }
            else phase = 2;
        }

        // the level of 60 frames per control tick
        void stepEnergies()
        {
            for (int k = 0; k < 60 && fi < nFrames; ++k, ++fi)
            {
                double s = 0.0; const float* a = mAudio.data() + (size_t) fi * (size_t) hop;
                for (int i = 0; i < hop; ++i) s += (double) a[i] * a[i];
                frameE[(size_t) fi] = (float) std::sqrt (s / hop);
            }
            if (fi >= nFrames) phase = 2;
        }

        void detect()
        {
            const int F = nFrames;
            for (int i = 0; i < F; ++i)
            {
                float m = 1.0e9f;
                for (int j = std::max (0, i - 50); j <= std::min (F - 1, i + 50); ++j) m = std::min (m, frameE[(size_t) j]);
                tmpE[(size_t) i] = m;
            }
            for (int i = 0; i < F; ++i)
            {
                double s = 0.0; int c = 0;
                for (int j = std::max (0, i - 25); j <= std::min (F - 1, i + 25); ++j) { s += tmpE[(size_t) j]; ++c; }
                floorE[(size_t) i] = std::max (1.0e-5f, (float) (s / c));
            }
            const float thr = (float) sk::dbToLin (prm[pSense]);
            auto active = [&] (int i) { return frameE[(size_t) i] > floorE[(size_t) i] * thr && frameE[(size_t) i] > 3.0e-4f; };

            int nc = 0, i = 0;
            while (i < F && nc < kCand)
            {
                if (! active (i)) { ++i; continue; }
                int first = i, last = i, j = i + 1, gap = 0;
                float pk = frameE[(size_t) i];
                for (; j < F; ++j)
                {
                    if (active (j)) { last = j; gap = 0; pk = std::max (pk, frameE[(size_t) j]); }
                    else if (++gap > 4) break;
                }
                int s = std::max (0, first - 2), e = last + 1, k = 0;
                while (e < F && k < 60 && frameE[(size_t) e] > floorE[(size_t) e] * 1.6f) { ++e; ++k; }
                e = std::min (std::min (F, e + 2), s + 300);
                if (e - s >= 3) cand[(size_t) nc++] = { s, e, pk };
                i = std::max (e, last + 1);
            }
            // keep the strongest kMaxEv, in time order
            std::sort (cand.begin(), cand.begin() + nc, [] (const Cand& a, const Cand& b) { return a.peak > b.peak; });
            nEv = std::min (nc, kMaxEv);
            std::sort (cand.begin(), cand.begin() + nEv, [] (const Cand& a, const Cand& b) { return a.fs < b.fs; });
            std::fill (isEv.begin(), isEv.end(), (char) 0);
            for (int n = 0; n < nEv; ++n)
            {
                auto& E = evs[(size_t) n];
                E.s = cand[(size_t) n].fs * hop; E.e = std::min (N, cand[(size_t) n].fe * hop);
                E.peak = cand[(size_t) n].peak; E.len = (float) ((double) (E.e - E.s) / sr);
                for (int f = cand[(size_t) n].fs; f < cand[(size_t) n].fe && f < maxFrames; ++f) isEv[(size_t) f] = 1;
                int zc = 0; const float* a = mAudio.data();
                for (int t = E.s + 1; t < E.e; ++t) zc += ((a[t] >= 0.0f) != (a[t - 1] >= 0.0f)) ? 1 : 0;
                const double zr = (double) zc / std::max (1, E.e - E.s);
                E.bright = (float) sk::clampd (zr / 0.25, 0.0, 1.0);
            }
            // rarity: how few events share this length and brightness
            int count[6][4] = {};
            auto bin = [&] (const Event& E, int& lb, int& bb)
            {
                lb = (int) sk::clampd (std::floor (std::log2 (std::max (0.05, (double) E.len) / 0.05)), 0.0, 5.0);
                bb = (int) sk::clampd (std::floor (E.bright * 4.0), 0.0, 3.0);
            };
            int minC = 1 << 30;
            for (int n = 0; n < nEv; ++n) { int a, b; bin (evs[(size_t) n], a, b); ++count[a][b]; }
            for (int n = 0; n < nEv; ++n) { int a, b; bin (evs[(size_t) n], a, b); minC = std::min (minC, count[a][b]); }
            for (int n = 0; n < nEv; ++n) { int a, b; bin (evs[(size_t) n], a, b); evs[(size_t) n].rs = (float) minC / (float) count[a][b]; }
            hist.fill (-1); histN = 0;
        }

        // the recording with every event replaced by a clean stretch from beside it
        void buildBed()
        {
            std::copy (mAudio.begin(), mAudio.begin() + N, bed.begin());
            auto clean = [&] (int c0, int c1)
            {
                if (c0 < 0 || c1 > N) return false;
                for (int f = c0 / hop; f <= (c1 - 1) / hop && f < maxFrames; ++f) if (isEv[(size_t) f]) return false;
                return true;
            };
            for (int n = 0; n < nEv; ++n)
            {
                const auto& E = evs[(size_t) n];
                const int s = E.s, e = E.e, len = e - s;
                if (len < 16) continue;
                const int xf = std::max (1, std::min ((int) (0.03 * sr), len / 4));
                int src = -1;
                if (clean (s - len - xf, s - xf)) src = s - len - xf;
                else if (clean (e + xf, e + xf + len)) src = e + xf;
                else
                {
                    long best = 1L << 40; const int step = hop * 20;
                    for (int c0 = 0; c0 + len <= N; c0 += step)
                        if (clean (c0, c0 + len)) { const long d = std::labs ((long) c0 - (long) s); if (d < best) { best = d; src = c0; } }
                }
                if (src >= 0)
                {
                    for (int k = 0; k < len; ++k)
                    {
                        double w = 1.0;
                        if (k < xf) w = (double) k / xf; else if (k >= len - xf) w = (double) (len - k) / xf;
                        const double wp = std::sin (w * 1.5707963267948966), wo = std::cos (w * 1.5707963267948966);
                        bed[(size_t) (s + k)] = (float) (mAudio[(size_t) (s + k)] * wo + mAudio[(size_t) (src + k)] * wp);
                    }
                }
                else   // nothing clean to borrow: a soft gate down to the floor
                {
                    for (int k = 0; k < len; ++k)
                    {
                        const int f = std::min (maxFrames - 1, (s + k) / hop);
                        const float g = std::min (1.0f, floorE[(size_t) f] * 1.2f / std::max (1.0e-6f, frameE[(size_t) f]));
                        bed[(size_t) (s + k)] = mAudio[(size_t) (s + k)] * g;
                    }
                }
            }
        }

        //======================================================================
        inline void bedSample (double& l, double& r)
        {
            const int off = (int) (width * std::min (0.09 * sr, (double) N * 0.25));
            const double wA = xfading ? std::cos (xfT * 1.5707963267948966) : 1.0, wB = xfading ? std::sin (xfT * 1.5707963267948966) : 0.0;
            Head& a = heads[(size_t) cur]; Head& b = heads[(size_t) (1 - cur)];
            auto rd = [&] (int p, int o) { int q = p + o; if (q >= N) q -= N; return (double) bed[(size_t) q]; };
            l = rd (a.pos, 0) * wA; r = rd (a.pos, off) * wA;
            if (xfading) { l += rd (b.pos, 0) * wB; r += rd (b.pos, off) * wB; }
            if (++a.pos >= N) a.pos = 0;
            if (xfading)
            {
                if (++b.pos >= N) b.pos = 0;
                xfT += 1.0 / (double) xfLen;
                if (xfT >= 1.0) { xfading = false; cur = 1 - cur; }
            }
            if (--segLeft <= 0 && ! xfading)
            {
                const int segLen = std::max ((int) (shuffle * sr), (int) (0.5 * sr));
                int cand = rng.below (N);
                for (int t = 0; t < 6; ++t)
                {
                    cand = rng.below (N);
                    int d = std::abs (cand - a.pos); d = std::min (d, N - d);
                    if (d > std::min (segLen, N / 4)) break;
                }
                b.pos = cand;
                xfLen = std::max ((int) (0.2 * sr), std::min ((int) (2.0 * sr), segLen / 3)); xfT = 0.0; xfading = true;
                segLeft = (int) (segLen * (0.8 + 0.4 * rng.uni())) + xfLen;
            }
        }

        void schedule (bool first)
        {
            const double mean = 1.0 / std::max (rateHz, 1.0e-6) * sr;
            const double u = std::max (1.0e-6, rng.uni());
            double gap = mean * ((1.0 - regular) * (-std::log (u)) + regular);
            if (first) gap *= 0.5;
            nextT = (long long) std::max (gap, 0.4 * sr);
        }

        void spawn()
        {
            Voice* f = nullptr;
            for (auto& v : voices) if (! v.on) { f = &v; break; }
            if (! f || nEv <= 0) return;
            // pick: weights from rarity, never one of the last few
            double w[kMaxEv], tot = 0.0;
            const int hold = std::min (3, nEv - 1);
            for (int i = 0; i < nEv; ++i)
            {
                bool recent = false;
                for (int h = 0; h < hold; ++h) if (hist[(size_t) h] == i) recent = true;
                w[i] = recent ? 0.0 : (1.0 - rarityP) + rarityP * (double) evs[(size_t) i].rs;
                tot += w[i];
            }
            int pick = 0;
            if (tot <= 0.0) pick = rng.below (nEv);
            else { double x = rng.uni() * tot; for (int i = 0; i < nEv; ++i) { x -= w[i]; if (x <= 0.0 || i == nEv - 1) { pick = i; break; } } }
            for (int h = 2; h > 0; --h) hist[(size_t) h] = hist[(size_t) (h - 1)];
            hist[0] = pick; ++histN;

            const auto& E = evs[(size_t) pick];
            const double st = spread * 2.0 * rng.bip();
            f->inc = std::pow (2.0, st / 12.0);
            const double d = distance * std::pow (rng.uni(), 0.7);
            f->gain = sk::dbToLin (3.0 * spread * rng.bip() - 9.0 * d);
            f->lpc = 1.0 - std::exp (-sk::twoPi * (17000.0 * std::pow (0.07, d)) / sr);
            const double th = (0.5 + 0.5 * spread * rng.bip()) * 0.5 * sk::pi;
            f->gl = std::cos (th) * 1.41421356; f->gr = std::sin (th) * 1.41421356;
            f->pos = f->start = (double) E.s; f->end = E.e; f->lp = 0.0;
            f->fadeIn = 0.006 * sr; f->fadeOut = std::min (0.04 * sr, 0.25 * (double) (E.e - E.s));
            f->on = true;
            evFlash[(size_t) pick] = 1.0f; lastPicked = pick; ++played;
            if (logN < kMaxLog) { spawnLog[(size_t) logN] = (int) (sampleCount); pickLog[(size_t) logN] = pick; }
            ++logN;
        }

    public:
        long long sampleCount = 0;   // set by tests (the time in samples) for the spawn log

    private:
        double sr = 48000.0;
        int cap = 0, hop = 480, maxFrames = 0, N = 0, nFrames = 0, fi = 0, nEv = 0;
        std::vector<float> mAudio, mMeta, bed, frameE, floorE, tmpE;
        std::vector<char> isEv;
        std::array<Event, kMaxEv> evs {};
        std::array<Cand, kCand> cand {};
        std::array<float, kNumParams> prm {};
        bool applied = false, ready = false, captureAllowed = true, forceOmen = false;
        int phase = 0, analysedVersion = -1, memVersion = 0, ctl = 0, senseQuiet = 0;
        float senseApplied = 8.0f;
        double rateHz = 0.1, regular = 0.3, rarityP = 0.5, spread = 0.4, distance = 0.3, evG = 1.0, bedG = 1.0, width = 0.6, shuffle = 8.0, dryAmt = 0.0, tOut = 1.0, outG = 1.0, cOut = 0.99;
        std::array<Head, 2> heads {}; int cur = 0; bool xfading = false; double xfT = 0.0; int xfLen = 1, segLeft = 0;
        std::array<Voice, kVoices> voices {};
        long long nextT = -1;
        std::array<int, 3> hist {}; int histN = 0, lastPicked = -1, played = 0;
        std::array<int, kMaxLog> spawnLog {}, pickLog {}; int logN = 0;
        std::array<float, kMaxEv> evFlash {};
        sk::Capture capture;
        sk::Limiter limiter;
        sk::Rng rng; unsigned int seedV = 1;
        double vBed = 0.0, vEv = 0.0;
    };
}
