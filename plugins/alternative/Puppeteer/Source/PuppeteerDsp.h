#pragma once

// Puppeteer DSP (plain C++, no JUCE): 25 modulation sources, published into the Summoner Link bus (SkLink.h)
// for the linked kit plugins to follow. The audio passes through untouched (Puppeteer's input feeds the
// Follower and the Transient envelope).
//
// Control rate: every 32 samples. Block start (setTransport): the LFO and step definitions are published if
// they changed, and the free-running phases with a time stamp (targets evaluate those sources themselves);
// the other values are published every 32 samples.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkLink.h"
#include "PuppeteerParams.h"
#include <array>
#include <cmath>
#include <cstring>

namespace ppt
{
    enum Events { evSlot = 1, evListen = 2 };   // evSlot: a = the Puppeteer slot (-1 none); evListen: a = k, b = target slot (-1 none), c = signal

    class Dsp
    {
    public:
        struct View
        {
            float value[kNumSources] {};
            float input = 0.0f;
            int hits = 0;
            int slot = -1;
            float stepPos[2] {};   // 0..1 of the cycle
            // 1.1.0, for the window's pictures: the LFOs and steps as defined and where they are (cycles, phase included)
            sk::link::Periodic defs[sk::link::kPeriodic] {};
            double cyc[sk::link::kPeriodic] {};
            float chaosX = 0.0f, chaosY = 0.0f;   // the attractor's position, about -1..1
            double ppq = 0.0;                      // the host's beat position (or a free count while stopped)
            bool playing = false;
        };

        Dsp() { prm.fill (0.0f); for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def; listen.fill ({ -1, 0 }); }

        // Lock Randomness restarts the engine from a clean copy: the link (the slot, the listened signals) stays
        Dsp& operator= (const Dsp& o)
        {
            if (this == &o) return *this;
            const int keepSlot = slot;
            const auto keepListen = listen;
            const auto keepPrm = prm;
            std::memcpy (static_cast<void*> (this), static_cast<const void*> (&o), sizeof (Dsp));
            slot = keepSlot; listen = keepListen; prm = keepPrm;
            pendingPlay = true;
            return *this;
        }
        Dsp (const Dsp& o) { std::memcpy (static_cast<void*> (this), static_cast<const void*> (&o), sizeof (Dsp)); }

        void prepare (double sampleRate)
        {
            sr = sampleRate > 0 ? sampleRate : 48000.0;
            reset();
        }
        void reset()
        {
            for (auto& p : ph) p = 0.0;
            for (auto& v : val) v = 0.0f;
            fol = 0.0; fast = slow = 0.0; hitEnv = 0.0; hitStage = 0; hitHold = 0; hits = 0; lastHits = 0;
            for (auto& r : rnd) r = RandomState {};
            lx = 0.1; ly = 0.0; lz = 0.0; rx = 0.1; ry = 0.0; rz = 0.0; logi = 0.37; logPh = 0.0; chaosSm = 0.0;
            for (auto& m : mth) m = MathState {};
            ctl = 0; blockSamples = 0;
            wasPlaying = false;
        }
        void regenerate (unsigned int s) { seed = s ? s : 0x51u; rng.seed (seed * 2654435761u + 13u); for (auto& r : rnd) r.init = false; }
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return 0; }

        void event (int type, float a, float b, float c)
        {
            if (type == evSlot) slot = (int) a;
            else if (type == evListen)
            {
                const int k = (int) a;
                if (k >= 0 && k < 4) listen[(size_t) k] = { (int) b, (int) c };
            }
        }

        void setParams (const float* p)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = p[i];
        }

        // block start: the host's tempo and position
        void setTransport (double b, double q, bool playing)
        {
            bpm = b > 1.0 ? b : 120.0;
            ppqBlock = q;
            isPlaying = playing;
            blockSamples = 0;
            if (playing && ! wasPlaying) pendingPlay = true;
            wasPlaying = playing;
            buildDefs();
            // free-running phases (for sync sources while playing: from the transport)
            for (int k = 0; k < sk::link::kPeriodic; ++k)
                if (defs[k].sync && isPlaying) ph[k] = ppqBlock / (defs[k].beats > 0.0f ? defs[k].beats : 1.0f);
            publishBlock();
        }

        void process (double inL, double inR, double* out)
        {
            out[0] = inL; out[1] = inR;
            for (int c = 2; c < sk::MaxOut; ++c) out[c] = 0.0;
            const double x = 0.5 * (std::fabs (inL) + std::fabs (inR));
            audioSample (x);
            ++blockSamples;
            if (++ctl >= sk::link::kSub) { ctl = 0; control (sk::link::kSub); }
        }

        // 5.1 and 7.1: every channel through untouched (they were folded to the front pair)
        void processMulti (const double* in, int numIn, double* out)
        {
            process (in[0], numIn > 1 ? in[1] : in[0], out);
            for (int c = 2; c < sk::MaxOut; ++c) out[c] = c < numIn ? in[c] : 0.0;
        }

        void fillView (View& v) const
        {
            for (int s = 0; s < kNumSources; ++s) v.value[s] = val[(size_t) s];
            v.input = (float) inView;
            v.hits = hits;
            v.slot = slot;
            for (int k = 0; k < 2; ++k)
            {
                const double c = ph[4 + k] + defs[4 + k].phase0;
                v.stepPos[k] = (float) (c - std::floor (c));
            }
            for (int k = 0; k < sk::link::kPeriodic; ++k) { v.defs[k] = defs[k]; v.cyc[k] = ph[k] + defs[k].phase0; }
            const int type = (int) std::lround (P (pChType));
            if (type == 0)      { v.chaosX = (float) (lx / 22.0); v.chaosY = (float) ((lz - 25.0) / 25.0); }
            else if (type == 1) { v.chaosX = (float) (rx / 12.0); v.chaosY = (float) (ry / 12.0); }
            else                { v.chaosX = (float) (2.0 * logi - 1.0); v.chaosY = (float) chaosSm; }
            v.ppq = ppqBlock + (double) blockSamples / sr * bpm / 60.0;
            v.playing = isPlaying;
        }

        // tests and the editor
        float value (int s) const { return val[(size_t) s]; }
        const sk::link::Periodic& periodic (int k) const { return defs[k]; }
        int slotIndex() const { return slot; }
        int hitCount() const { return hits; }

    private:
        struct RandomState { bool init = false; double cur = 0.0, next = 0.0, out = 0.0; int64_t cycle = -1; int seenHits = 0; };
        struct MathState { double lag = 0.0, hold = 0.0; bool bHigh = false; };

        float P (int i) const { return prm[(size_t) i]; }

        void buildDefs()
        {
            sk::link::Periodic d[sk::link::kPeriodic] {};
            for (int k = 0; k < 4; ++k)
            {
                auto& o = d[k];
                o.kind = 1;
                o.shape = (int) std::lround (P (lfoP (k, lShape)));
                o.sync = P (lfoP (k, lSync)) > 0.5f ? 1 : 0;
                o.bipolar = P (lfoP (k, lPolar)) < 0.5f ? 1 : 0;
                o.rateHz = P (lfoP (k, lRate));
                o.beats = kDivBeats[clampDiv (P (lfoP (k, lDiv)))];
                o.phase0 = P (lfoP (k, lPhase)) / 360.0f;
                o.seed = seed * 0x9E3779B1u + (uint32_t) k * 7919u;
            }
            for (int k = 0; k < 2; ++k)
            {
                auto& o = d[4 + k];
                o.kind = 2;
                o.len = (int) std::lround (P (stepP (k, sLen)));
                if (o.len < 1) o.len = 1;
                if (o.len > 16) o.len = 16;
                o.sync = P (stepP (k, sSync)) > 0.5f ? 1 : 0;
                o.bipolar = 1;
                o.rateHz = P (stepP (k, sRate)) / (float) o.len;            // whole cycles per second
                o.beats = kDivBeats[clampDiv (P (stepP (k, sDiv)))] * (float) o.len;
                o.glide = P (stepP (k, sGlide)) / 100.0f;
                for (int s = 0; s < 16; ++s) o.steps[s] = P (stepP (k, s)) / 100.0f;
            }
            if (std::memcmp (d, defs, sizeof d) != 0)
            {
                std::memcpy (defs, d, sizeof d);
                defsDirty = true;
            }
        }
        static int clampDiv (float v) { const int i = (int) std::lround (v); return i < 0 ? 0 : (i > 20 ? 20 : i); }

        void publishBlock()
        {
            auto* bus = sk::link::globalBus();
            if (bus == nullptr || slot < 0 || slot >= sk::link::kPups) return;
            sk::link::PupWriter::beat (*bus, slot);
            if (defsDirty || slot != publishedSlot) { sk::link::PupWriter::defs (*bus, slot, defs); defsDirty = false; publishedSlot = slot; }
            sk::link::Anchor a[sk::link::kPeriodic] {};
            const int64_t now = sk::link::nowUs();
            for (int k = 0; k < sk::link::kPeriodic; ++k) a[k] = { ph[k], sk::link::cycleRate (defs[k], bpm), now };
            sk::link::PupWriter::anchors (*bus, slot, a);
        }

        void audioSample (double x)
        {
            // follower: a peak envelope
            const double atk = 1.0 - std::exp (-1.0 / (0.001 * P (pFolAtk) * sr));
            const double rel = 1.0 - std::exp (-1.0 / (0.001 * P (pFolRel) * sr));
            fol += (x - fol) * (x > fol ? atk : rel);
            inView = inView * 0.9995 + 0.0005 * x;

            // transient: a fast envelope jumping above a slow one
            fast += (x - fast) * (x > fast ? 0.5 : 1.0 - std::exp (-1.0 / (0.012 * sr)));
            slow += (x - slow) * (x > slow ? 1.0 - std::exp (-1.0 / (0.040 * sr)) : 1.0 - std::exp (-1.0 / (0.250 * sr)));
            const double sens = P (pHitSens) / 100.0;
            const double ratio = 1.15 + (1.0 - sens) * 3.0;
            const double floorLin = std::pow (10.0, (-30.0 - 30.0 * sens) / 20.0);
            if (hitHold > 0) --hitHold;
            else if (fast > floorLin && fast > slow * ratio)
            {
                hitStage = 1; ++hits;
                hitHold = (int) (0.06 * sr);
            }
            if (hitStage == 1)
            {
                const double a = P (pHitAtk) < 0.05f ? 1.0 : 1.0 / (0.001 * P (pHitAtk) * sr);
                hitEnv += a;
                if (hitEnv >= 1.0) { hitEnv = 1.0; hitStage = 2; }
            }
            else if (hitStage == 2)
            {
                hitEnv *= std::exp (-6.9 / (0.001 * P (pHitDecay) * sr));   // -60 dB over the decay
                if (hitEnv < 1.0e-4) { hitEnv = 0.0; hitStage = 0; }
            }
        }

        void control (int n)
        {
            const double dt = (double) n / sr;
            const double ppqNow = ppqBlock + (double) blockSamples / sr * bpm / 60.0;

            for (int m = 0; m < 8; ++m) val[(size_t) (srcMacro + m)] = P (pMacro1 + m) / 100.0f;

            for (int k = 0; k < sk::link::kPeriodic; ++k)
            {
                const auto& d = defs[k];
                if (d.sync && isPlaying) ph[k] = ppqNow / (d.beats > 0.0f ? d.beats : 1.0f);
                else ph[k] += sk::link::cycleRate (d, bpm) * dt;
                val[(size_t) (k < 4 ? srcLfo + k : srcSteps + k - 4)] = sk::link::evalPeriodic (d, ph[k] + d.phase0);
            }

            {
                const double db = 20.0 * std::log10 (fol + 1.0e-9) + P (pFolGain);
                val[srcFollower] = (float) std::fmin (1.0, std::fmax (0.0, (db + 60.0) / 60.0));
                val[srcTransient] = (float) hitEnv;
            }

            for (int k = 0; k < 2; ++k) randomSource (k, dt, ppqNow);
            chaos (dt);
            for (int k = 0; k < 2; ++k) math (k, dt);

            auto* bus = sk::link::globalBus();
            for (int k = 0; k < 4; ++k)
            {
                float v = 0.0f;
                const auto& L = listen[(size_t) k];
                if (bus != nullptr && L.slot >= 0 && L.slot < sk::link::kTargets && L.signal >= 0 && L.signal < sk::link::kSignals)
                    v = bus->t[L.slot].signal[L.signal].load (std::memory_order_relaxed);
                val[(size_t) (srcListen + k)] = std::fmin (1.0f, std::fmax (0.0f, v));
            }
            pendingPlay = false;
            lastHits = hits;

            if (bus != nullptr && slot >= 0 && slot < sk::link::kPups)
                sk::link::PupWriter::values (*bus, slot, val.data());
        }

        void randomSource (int k, double dt, double ppqNow)
        {
            auto& r = rnd[(size_t) k];
            const int mode = (int) std::lround (P (rndP (k, rMode)));
            if (! r.init) { r.cur = rng.bip(); r.next = rng.bip(); r.out = r.cur; r.init = true; r.cycle = -1; r.seenHits = hits; }
            double target = r.cur;
            if (mode <= 1)
            {
                const bool sync = P (rndP (k, rSync)) > 0.5f;
                double& phs = rph[(size_t) k];
                if (sync && isPlaying) phs = ppqNow / kDivBeats[clampDiv (P (rndP (k, rDiv)))];
                else phs += (sync ? bpm / 60.0 / kDivBeats[clampDiv (P (rndP (k, rDiv)))] : (double) P (rndP (k, rRate))) * dt;
                const int64_t c = (int64_t) std::floor (phs);
                if (c != r.cycle)
                {
                    if (r.cycle != -1) { r.cur = r.next; r.next = rng.bip(); }   // (the first cycle keeps the first value)
                    r.cycle = c;
                }
                const double f = phs - std::floor (phs);
                target = mode == 0 ? r.cur : r.cur + (r.next - r.cur) * (0.5 - 0.5 * std::cos (3.14159265358979 * f));
            }
            else if (mode == 2)
            {
                if (hits != r.seenHits) { r.cur = rng.bip(); r.seenHits = hits; }
                target = r.cur;
            }
            else
            {
                if (pendingPlay) r.cur = rng.bip();
                target = r.cur;
            }
            const double sm = P (rndP (k, rSmooth)) / 100.0;
            if (sm <= 0.001) r.out = target;
            else r.out += (target - r.out) * (1.0 - std::exp (-dt / (sm * sm * 1.5)));
            val[(size_t) (srcRandom + k)] = (float) r.out;
        }

        void chaos (double dt)
        {
            const int type = (int) std::lround (P (pChType));
            const double speed = P (pChSpeed), ch = P (pChChar) / 100.0;
            double out = 0.0;
            if (type == 0)
            {
                const double sigma = 10.0, rho = 20.0 + 30.0 * ch, beta = 8.0 / 3.0;
                const int steps = 4;
                const double h = dt * speed * 1.2 / steps;
                for (int s = 0; s < steps; ++s)
                {
                    const double dx = sigma * (ly - lx), dy = lx * (rho - lz) - ly, dz = lx * ly - beta * lz;
                    lx += h * dx; ly += h * dy; lz += h * dz;
                }
                if (! std::isfinite (lx) || std::fabs (lx) > 1.0e3) { lx = 0.1; ly = 0.0; lz = 0.0; }
                out = lx / 20.0;
            }
            else if (type == 1)
            {
                const double a = 0.2, b = 0.2, c = 4.0 + 6.0 * ch;
                const int steps = 4;
                const double h = dt * speed * 6.0 / steps;
                for (int s = 0; s < steps; ++s)
                {
                    const double dx = -ry - rz, dy = rx + a * ry, dz = b + rz * (rx - c);
                    rx += h * dx; ry += h * dy; rz += h * dz;
                }
                if (! std::isfinite (rx) || std::fabs (rx) > 1.0e3) { rx = 0.1; ry = 0.0; rz = 0.0; }
                out = rx / 12.0;
            }
            else
            {
                const double r = 3.56 + 0.44 * ch;
                logPh += dt * speed * 4.0;
                while (logPh >= 1.0) { logPh -= 1.0; logi = r * logi * (1.0 - logi); if (logi <= 0.0 || logi >= 1.0 || ! std::isfinite (logi)) logi = 0.37; }
                out = 2.0 * logi - 1.0;
            }
            out = std::fmin (1.0, std::fmax (-1.0, out));
            const double sm = P (pChSmooth) / 100.0;
            if (sm <= 0.001) chaosSm = out;
            else chaosSm += (out - chaosSm) * (1.0 - std::exp (-dt / (sm * sm * 1.0)));
            val[srcChaos] = (float) chaosSm;
        }

        void math (int k, double dt)
        {
            auto& m = mth[(size_t) k];
            const int op = (int) std::lround (P (mathP (k, xOp)));
            int ia = (int) std::lround (P (mathP (k, xA))), ib = (int) std::lround (P (mathP (k, xB)));
            ia = ia < 0 ? 0 : (ia >= kNumSources ? kNumSources - 1 : ia);
            ib = ib < 0 ? 0 : (ib >= kNumSources ? kNumSources - 1 : ib);
            const double A = val[(size_t) ia], B = val[(size_t) ib], amt = P (mathP (k, xAmt)) / 100.0;
            double o = 0.0;
            switch (op)
            {
                case 0: o = A + B; break;
                case 1: o = A - B; break;
                case 2: o = A * B; break;
                case 3: o = std::fmin (A, B); break;
                case 4: o = std::fmax (A, B); break;
                case 5: o = A + (B - A) * amt; break;
                case 6:
                {
                    const double tc = 0.005 + amt * amt * 2.0;
                    m.lag += (A - m.lag) * (1.0 - std::exp (-dt / tc));
                    o = m.lag;
                    break;
                }
                case 7: { const double st = 2.0 + std::floor (amt * 14.0); o = std::floor (A * st + 0.5) / st; break; }
                case 8: o = sourceBipolar (ia, prm.data()) ? -A : 1.0 - A; break;
                case 9: o = std::fabs (A); break;
                case 10:
                {
                    const bool hi = B > 0.5;
                    if (hi && ! m.bHigh) m.hold = A;
                    m.bHigh = hi;
                    o = m.hold;
                    break;
                }
                default: o = A * amt * 2.0; break;
            }
            val[(size_t) (srcMath + k)] = (float) std::fmin (1.0, std::fmax (-1.0, o));
        }

        struct Listen { int slot; int signal; };

        double sr = 48000.0, bpm = 120.0, ppqBlock = 0.0;
        bool isPlaying = false, wasPlaying = false, pendingPlay = true, defsDirty = true;
        int ctl = 0, blockSamples = 0, slot = -1, publishedSlot = -1;
        unsigned int seed = 0x51u;
        sk::Rng rng;
        std::array<float, kNumParams> prm {};
        std::array<float, kNumSources> val {};
        sk::link::Periodic defs[sk::link::kPeriodic] {};
        double ph[sk::link::kPeriodic] {};
        double fol = 0.0, fast = 0.0, slow = 0.0, hitEnv = 0.0, inView = 0.0;
        int hitStage = 0, hitHold = 0, hits = 0, lastHits = 0;
        std::array<RandomState, 2> rnd {};
        std::array<double, 2> rph {};
        double lx = 0.1, ly = 0.0, lz = 0.0, rx = 0.1, ry = 0.0, rz = 0.0, logi = 0.37, logPh = 0.0, chaosSm = 0.0;
        std::array<MathState, 2> mth {};
        std::array<Listen, 4> listen {};
    };
}
