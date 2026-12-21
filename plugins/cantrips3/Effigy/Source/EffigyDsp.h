#pragma once

// Effigy DSP (plain C++): a mouth performs, something else is heard.
//
// The mouth (mono) is read three ways, all causal:
//   HITS   an onset (the fast envelope jumping over the slow one). 6 ms after it, its strength (the peak) and its colour (the share of
//          zero crossings: a "b" is low, a "t" is high) are known and the strike is made.
//   AIR    the level of what is loud and not pitched (fwoosh, shh, tss), with its colour.
//   VOICE  the level of what is loud and pitched (hum, grr, aaah), with its pitch (sk::Yin).
// The three are remade by a material. Steel, Stone and Flesh are a bank of struck modes plus noise and pulse sources; Fire is noise
// bursts, roar and crackle. Up to four samples of your own can take the material's place (Samples): a hit plays the one whose colour is
// nearest, air and voice run grains of the longest one, the voice's grains tuned to your pitch.
// A take (slot 0) can be rendered again with other seeds (renderTake): that is the set of variations.
// No allocation in process(). The engine holds no pointers to sample memory: it is bound every sample (bind()).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "EffigyParams.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace efg
{
    constexpr int kModes = 12, kSamples = 4, kSlots = 1 + kSamples;
    constexpr double kTwoPi = 6.283185307179586;

    inline double softLimit (double x)
    {
        const double a = std::abs (x);
        if (a < 0.8) return x;
        return (x < 0 ? -1.0 : 1.0) * (0.8 + 0.18 * std::tanh ((a - 0.8) / 0.18));
    }

    struct Settings
    {
        int material = matSteel;
        double samples = 0.7, size = 0.0, ring = 0.5, hits = 0.75, air = 0.7, voice = 0.7, weight = 0.35, follow = 1.0, sense = 0.55,
               debris = 0.4, vary = 0.4, mouth = 0.0, width = 0.5, outG = 1.0;

        static Settings from (const float* p)
        {
            Settings s;
            s.material = std::max (0, std::min ((int) kNumMaterials - 1, (int) std::lround (p[pMaterial])));
            s.samples = p[pSamples] * 0.01; s.size = p[pSize] * 0.01; s.ring = p[pRing] * 0.01; s.hits = p[pHits] * 0.01;
            s.air = p[pAir] * 0.01; s.voice = p[pVoice] * 0.01; s.weight = p[pWeight] * 0.01; s.follow = p[pFollow] * 0.01;
            s.sense = p[pSense] * 0.01; s.debris = p[pDebris] * 0.01; s.vary = p[pVary] * 0.01; s.mouth = p[pMouth] * 0.01;
            s.width = p[pWidth] * 0.01; s.outG = sk::dbToLin (p[pOutput]);
            return s;
        }
    };

    // what is known of a sample: its length, the gain that brings its peak to 0.7, and its colour (0 low .. 1 bright)
    struct SampleInfo { int len = 0; float gain = 1.0f, colour = 0.0f; };

    inline double colourOf (double crossingsPerSample, double sr)
    {
        const double hz = 0.5 * crossingsPerSample * sr;          // 100 Hz .. 6 kHz on a log scale
        return sk::clampd (std::log (std::max (100.0, hz) / 100.0) / std::log (60.0), 0.0, 1.0);
    }

    inline SampleInfo describe (const float* x, int len, double sr)
    {
        SampleInfo s;
        if (x == nullptr || len < 64) return s;
        s.len = len;
        float pk = 1.0e-4f;
        for (int i = 0; i < len; ++i) pk = std::max (pk, std::abs (x[i]));
        s.gain = 0.7f / pk;
        const int n = std::min (len, (int) (0.4 * sr));
        int cross = 0;
        for (int i = 1; i < n; ++i) if ((x[i] >= 0.0f) != (x[i - 1] >= 0.0f)) ++cross;
        s.colour = (float) colourOf ((double) cross / (double) n, sr);
        return s;
    }

    //==========================================================================
    class Engine
    {
    public:
        struct Meters { float hit = 0.0f, hitColour = 0.0f, air = 0.0f, voice = 0.0f, colour = 0.0f, pitch = 150.0f, level = 0.0f; int hitCount = 0; };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            yin.prepare (sr);
            fastA = coef (0.0008); fastR = coef (0.018); slowA = coef (0.025); slowR = coef (0.12);
            smA = coef (0.006); smR = coef (0.04);
            reset();
        }

        void reset()
        {
            rng.seed (seedValue * 2654435761u + 77u);
            yin.reset();
            fe = se = 0.0; holdoff = 0; wait = 0; hitPeak = 0.0; hitCross = 0; prevX = 0.0; zc = 0.0; airSm = voiceSm = 0.0;
            colSm = 0.0; pitchSm = 150.0; since = 1000000;
            meters = Meters();
            for (auto& b : bank) for (auto& m : b) m = Mode();
            for (auto& v : voices) v.on = false;
            for (auto& g : grains) g.on = false;
            for (auto& c : clicks) c.on = false;
            exc = Excite(); burst = Burst(); thump = Thump(); squelch = Squelch();
            nLp = nLp2 = brown = 0.0; phase = 0.0; grindEnv = 0.0; flutter = 0.0; flutterT = 0.0; grainClock = 0.0;
            for (auto& f : bp) f.reset();
            tuned = -1;
            dirty = true;
        }

        void seed (unsigned s) { seedValue = s ? s : 1u; }
        void set (const Settings& s)
        {
            if (s.material != st.material || s.size != st.size || s.ring != st.ring || s.vary != st.vary) dirty = true;
            st = s;
        }
        const Meters& get() const { return meters; }

        // the sample memory: slot k (0..3) starts at base + (k + 1) * cap
        void bind (const float* base, int cap, const SampleInfo* info) { mem = base; slotCap = cap; inf = info; }

        inline void process (double x, double& outL, double& outR)
        {
            if (dirty) tune();
            analyse (x);
            const bool have = inf != nullptr && mem != nullptr && (inf[0].len > 0 || inf[1].len > 0 || inf[2].len > 0 || inf[3].len > 0);
            const double blend = have ? st.samples : 0.0;
            const double gm = blend >= 0.999 ? 0.0 : std::cos (blend * 1.5707963267948966), gs = blend <= 0.001 ? 0.0 : std::sin (blend * 1.5707963267948966);

            double l = 0.0, r = 0.0, ml = 0.0, mr = 0.0;
            material (ml, mr);
            static const double level[kNumMaterials] = { 0.27, 0.15, 0.36, 0.8 };   // the hits of all four peak about alike
            l += ml * gm * level[st.material]; r += mr * gm * level[st.material];
            if (gs > 0.0) { double sl = 0.0, srr = 0.0; sampleLayer (sl, srr); l += sl * gs; r += srr * gs; }

            // the weight under a hit, whatever the material
            if (thump.env > 1.0e-5)
            {
                thump.ph += thump.hz / sr; if (thump.ph >= 1.0) thump.ph -= 1.0;
                thump.hz += (thump.end - thump.hz) * thump.glide;
                thump.rise = std::min (1.0, thump.rise + 1.0 / (0.003 * sr));
                const double v = std::sin (kTwoPi * thump.ph) * thump.env * thump.rise * 0.55;
                thump.env *= thump.decay;
                l += v; r += v;
            }
            // width
            const double mid = 0.5 * (l + r), side = 0.5 * (l - r) * (st.width * 2.0);
            l = mid + side; r = mid - side;
            l += x * st.mouth; r += x * st.mouth;
            outL = l; outR = r;
            const double a = std::abs (l) + std::abs (r);
            meters.level = (float) std::max ((double) meters.level * 0.9995, std::min (1.0, a));
            meters.hit *= 0.9996f;
        }

    private:
        struct Mode { double c1 = 0, c2 = 0, b = 0, y1 = 0, y2 = 0, hz = 0, amp = 0; };
        struct Voice { bool on = false; int slot = 0; double pos = 0, rate = 1, gain = 0, pl = 0.7, pr = 0.7; };
        struct Grain { bool on = false; int slot = 0; double pos = 0, rate = 1, gain = 0, pl = 0.7, pr = 0.7; int age = 0, len = 1; };
        struct Click { bool on = false; double env = 0, decay = 0.99, hz = 3000, ph = 0, amp = 0, pl = 0.7, pr = 0.7, noise = 0.6, glide = 0; };
        struct Excite { double amp = 0, noise = 0, nDecay = 0.99; int pos = 0, len = 0; };
        struct Burst { double env = 0, decay = 0.999, lp = 0, f = 200, top = 3000, up = 0.01; double l1 = 0, l2 = 0, r1 = 0, r2 = 0, rise = 0; };
        struct Thump { double env = 0, decay = 0.999, hz = 90, end = 45, glide = 0.001, ph = 0, rise = 0; };
        struct Squelch { double env = 0, decay = 0.999, f = 1500, ratio = 0.9995; };
        struct Bp
        {   // a topology-preserving band-pass, safe to sweep every sample
            double ic1 = 0, ic2 = 0;
            void reset() { ic1 = ic2 = 0; }
            inline double run (double x, double g, double k)
            {
                const double a1 = 1.0 / (1.0 + g * (g + k)), v3 = x - ic2, v1 = a1 * ic1 + g * a1 * v3, v2 = ic2 + g * v1;
                ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
                return v1 * k;
            }
        };

        double coef (double secs) const { return 1.0 - std::exp (-1.0 / (secs * sr)); }
        double gOf (double hz) const { return std::tan (3.141592653589793 * sk::clampd (hz, 30.0, sr * 0.45) / sr); }
        double sizeFreq() const { return std::pow (2.0, -1.6 * st.size); }
        double sizeTime() const { return std::pow (2.0, 1.0 * st.size); }
        double ringTime() const { return std::pow (2.0, 3.0 * (st.ring - 0.5)); }

        // the modes of the material, detuned by the seed (more with Vary); left and right a touch apart
        void tune()
        {
            dirty = false;
            static const double ratio[3][kModes] =
            {
                { 1.0, 1.47, 2.32, 3.10, 4.25, 5.43, 6.63, 8.02, 9.38, 10.9, 12.2, 14.6 },
                { 1.0, 1.31, 1.76, 2.18, 2.64, 3.37, 4.02, 4.71, 5.89, 7.10, 8.80, 11.3 },
                { 1.0, 1.58, 2.21, 2.90, 3.83, 4.70, 6.10, 7.40, 9.10, 11.0, 13.5, 16.0 }
            };
            const int m = std::min (2, st.material);
            const double f0 = (m == matSteel ? 410.0 : m == matStone ? 210.0 : 85.0) * sizeFreq();
            const double t0 = (m == matSteel ? 1.7 : m == matStone ? 0.085 : 0.07) * sizeTime() * ringTime();
            sk::Rng r; r.seed (seedValue * 747796405u + (unsigned) st.material * 2891336453u + 5u);
            double norm = 0.0;
            for (int k = 0; k < kModes; ++k)
            {
                const double det = 1.0 + r.bip() * (0.015 + 0.07 * st.vary);
                const double amp = std::pow (ratio[m][k], m == matSteel ? -0.35 : m == matStone ? -0.45 : -0.9) * r.range (0.6, 1.0);
                const double t = t0 * std::pow (ratio[m][k], m == matSteel ? -0.45 : -0.6);
                for (int c = 0; c < 2; ++c)
                {
                    auto& md = bank[(size_t) c][(size_t) k];
                    md.hz = std::min (f0 * ratio[m][k] * det * (c == 0 ? 0.9985 : 1.0015), sr * 0.45);
                    const double rad = std::exp (-6.9078 / (std::max (0.01, t) * sr)), w = kTwoPi * md.hz / sr;
                    md.c1 = 2.0 * rad * std::cos (w); md.c2 = -rad * rad; md.b = std::sin (w); md.amp = amp;
                }
                norm += amp;
            }
            modeNorm = 1.0 / std::max (1.0, norm * 0.55);
            tuned = st.material;
        }

        inline void strikeModes (double xl, double xr, double& l, double& r)
        {
            for (int c = 0; c < 2; ++c)
            {
                const double x = c == 0 ? xl : xr;
                double sum = 0.0;
                for (auto& m : bank[(size_t) c])
                {
                    double y = m.b * x + m.c1 * m.y1 + m.c2 * m.y2;
                    if (std::abs (y) < 1.0e-18) y = 0.0;
                    m.y2 = m.y1; m.y1 = y;
                    sum += y * m.amp;
                }
                (c == 0 ? l : r) += sum * modeNorm;
            }
        }

        //------------------------------------------------------------------ the mouth
        void analyse (double x)
        {
            const double a = std::abs (x);
            fe += (a - fe) * (a > fe ? fastA : fastR);
            se += (a - se) * (a > se ? slowA : slowR);
            const bool crossed = (x >= 0.0) != (prevX >= 0.0);
            prevX = x;
            zc += ((crossed ? 1.0 : 0.0) - zc) * 0.002;
            yin.push (x);

            const double thrDb = -30.0 - 30.0 * st.sense;            // -30 .. -60 dB
            const double thr = sk::dbToLin ((float) thrDb);
            const double db = 20.0 * std::log10 (fe + 1.0e-9);
            const double lv = sk::clampd ((db - thrDb) / (-8.0 - thrDb), 0.0, 1.0);

            ++since;
            if (holdoff > 0) --holdoff;
            if (wait > 0)
            {
                hitPeak = std::max (hitPeak, a);
                if (crossed) ++hitCross;
                if (--wait == 0) strike (hitPeak, colourOf ((double) hitCross / (double) waitLen, sr), thrDb);
            }
            else if (holdoff == 0 && fe > thr && fe > se * 1.9)
            {
                waitLen = std::max (8, (int) (0.006 * sr));
                wait = waitLen; hitPeak = a; hitCross = crossed ? 1 : 0;
                holdoff = (int) (0.09 * sr);
            }

            colSm += (colourOf (zc, sr) - colSm) * 0.002;
            const bool voiced = yin.voiced && yin.f0 > 40.0;
            // a hit's first moments are the hit's, not breath or voice
            const double duck = sk::clampd ((double) since / (0.07 * sr), 0.15, 1.0);
            const double body = fe > thr ? lv * duck : 0.0;
            const double wantV = voiced ? body : 0.0, wantA = voiced ? 0.0 : body;
            voiceSm += (wantV - voiceSm) * (wantV > voiceSm ? smA : smR);
            airSm += (wantA - airSm) * (wantA > airSm ? smA : smR);
            if (voiced) pitchSm += (yin.f0 - pitchSm) * 0.004;
            meters.air = (float) airSm; meters.voice = (float) voiceSm; meters.colour = (float) colSm; meters.pitch = (float) pitchSm;
        }

        //------------------------------------------------------------------ the strike
        void strike (double peak, double colour, double thrDb)
        {
            const double db = 20.0 * std::log10 (peak + 1.0e-9);
            const double s = sk::clampd (0.25 + 0.75 * (db - thrDb) / (-6.0 - thrDb), 0.1, 1.0);
            since = 0;
            meters.hit = (float) s; meters.hitColour = (float) colour; ++meters.hitCount;
            const double amp = s * st.hits;
            if (st.weight > 0.0 && st.hits > 0.0)
            {
                thump.env = st.weight * amp; thump.decay = std::exp (-6.9 / (0.16 * sizeTime() * sr)); thump.rise = 0.0; thump.ph = 0.0;
                thump.hz = 105.0 * std::sqrt (sizeFreq()) * (1.0 + 0.2 * colour); thump.end = thump.hz * 0.45; thump.glide = coef (0.04);
            }
            if (st.hits <= 0.0) return;
            const double jit = 1.0 + rng.bip() * 0.12 * st.vary;
            switch (st.material)
            {
                case matSteel:
                    exc.len = std::max (2, (int) ((0.0005 - 0.0004 * colour) * sr * jit)); exc.pos = 0; exc.amp = amp * 0.9;
                    exc.noise = amp * 0.25; exc.nDecay = std::exp (-1.0 / (0.004 * sr));
                    scatter (amp * st.debris * 0.35, 6, 0.09, 3500.0, 9000.0, 0.02, 0.2, 0.0);
                    break;
                case matStone:
                    exc.len = std::max (2, (int) ((0.0012 - 0.0009 * colour) * sr * jit)); exc.pos = 0; exc.amp = amp * 1.0;
                    exc.noise = amp * 0.9; exc.nDecay = std::exp (-1.0 / (0.007 * sr));
                    scatter (amp * st.debris * 0.8, 14, 0.35 * sizeTime(), 900.0, 6000.0, 0.008, 0.9, 0.0);
                    break;
                case matFlesh:
                    exc.len = std::max (2, (int) (0.006 * sr * jit)); exc.pos = 0; exc.amp = amp * 0.55;
                    exc.noise = amp * 0.12; exc.nDecay = std::exp (-1.0 / (0.02 * sr));
                    squelch.env = amp * (0.5 + 0.5 * st.debris); squelch.decay = std::exp (-6.9 / (0.16 * sizeTime() * (0.6 + st.ring) * sr));
                    squelch.f = (1300.0 + 1600.0 * colour) * sizeFreq() * jit; squelch.ratio = std::exp (-1.0 / (0.05 * sizeTime() * sr));
                    scatter (amp * st.debris * 0.5, 7, 0.25 * sizeTime(), 300.0, 1100.0, 0.03, 0.0, 0.00012);
                    break;
                default:
                    burst.env = amp; burst.decay = std::exp (-6.9 / (0.35 * sizeTime() * ringTime() * sr)); burst.f = 150.0;
                    burst.top = (1500.0 + 5000.0 * colour) * sizeFreq() * jit; burst.up = coef (0.02 * sizeTime()); burst.rise = 0.0;
                    scatter (amp * (0.25 + st.debris * 0.75), 12, 0.4 * sizeTime(), 1500.0, 8000.0, 0.004, 0.85, 0.0);
                    break;
            }
            sampleHit (amp, colour, jit);
        }

        // loose bits after a hit: clicks, drips or sparks, spread over 'span' seconds (negative env = waiting)
        void scatter (double amp, int count, double span, double lo, double hi, double tau, double noise, double glide)
        {
            if (amp <= 0.001) return;
            const double sf = std::sqrt (sizeFreq());
            for (int i = 0; i < count; ++i)
                startClick (amp * rng.range (0.15, 0.6), rng.range (lo, hi) * sf, tau * rng.range (0.5, 1.5), noise, glide,
                            (int) (rng.uni() * rng.uni() * span * sr));
        }

        void startClick (double amp, double hz, double tau, double noise, double glide, int delay)
        {
            for (auto& c : clicks)
                if (! c.on)
                {
                    c.on = true; c.amp = amp; c.hz = std::min (hz, sr * 0.4); c.decay = std::exp (-1.0 / (std::max (0.0005, tau) * sr));
                    c.env = -(double) delay - 1.0; c.noise = noise; c.glide = glide; c.ph = 0.0;
                    const double a = rng.uni() * 1.5707963267948966;
                    c.pl = std::cos (a); c.pr = std::sin (a);
                    return;
                }
        }

        //------------------------------------------------------------------ the material
        void material (double& outL, double& outR)
        {
            const double air = airSm * st.air, voice = voiceSm * st.voice;
            const double white = rng.bip(), white2 = rng.bip();
            const double sf = sizeFreq();
            const double pitchRatio = std::pow (sk::clampd (pitchSm / 150.0, 0.35, 4.0), st.follow);

            // loose clicks, drips, sparks
            for (auto& c : clicks)
            {
                if (! c.on) continue;
                if (c.env < 0.0) { c.env += 1.0; if (c.env >= 0.0) c.env = 1.0; else continue; }
                c.ph += c.hz / sr; if (c.ph >= 1.0) c.ph -= 1.0;
                if (c.glide != 0.0) c.hz = std::min (sr * 0.4, c.hz * (1.0 + c.glide * 48000.0 / sr));
                const double v = (c.noise * rng.bip() + (1.0 - c.noise) * std::sin (kTwoPi * c.ph)) * c.env * c.amp * 0.6;
                c.env *= c.decay;
                outL += v * c.pl; outR += v * c.pr;
                if (c.env < 0.001) c.on = false;
            }

            // the strike's contact pulse (into the modes)
            double pulse = 0.0;
            if (exc.pos < exc.len) { pulse = exc.amp * std::sin (3.141592653589793 * (exc.pos + 0.5) / exc.len) * std::min (1.0, 12.0 / exc.len) * 1.6; ++exc.pos; }
            double nl = 0.0, nr = 0.0;
            if (exc.noise > 1.0e-5) { nl = white * exc.noise * 0.12; nr = white2 * exc.noise * 0.12; exc.noise *= exc.nDecay; }

            // grit under air and voice (the denser the louder)
            const double loose = std::max (air, voice) * st.debris;
            if (loose > 0.02)
            {
                const int m = st.material;
                const double rate = (m == matStone ? 140.0 : m == matFire ? 90.0 : m == matFlesh ? 22.0 : 14.0) * loose;
                if (rng.uni() < rate / sr)
                    startClick (rng.range (0.1, 0.45) * loose, (m == matFlesh ? rng.range (250.0, 900.0) : rng.range (1500.0, 7000.0)) * std::sqrt (sf),
                                m == matFlesh ? 0.03 : 0.003, m == matFlesh ? 0.0 : 0.85, m == matFlesh ? 0.00015 : 0.0, 0);
            }

            // a voice is a train of catches and slips at its pitch (stick-slip), jittered
            double grind = 0.0;
            if (voice > 0.001 && st.material != matFire)
            {
                const double base = (st.material == matSteel ? 150.0 : st.material == matStone ? 55.0 : 75.0) * pitchRatio * std::pow (2.0, -0.8 * st.size);
                phase += base * grindJit / sr;
                if (phase >= 1.0)
                {
                    phase -= 1.0;
                    grindJit = 1.0 + rng.bip() * (st.material == matStone ? 0.45 : st.material == matFlesh ? 0.12 : 0.04);
                    grindEnv = rng.range (0.6, 1.0);
                }
                grindEnv *= std::exp (-1.0 / (0.0016 * sr));
                grind = grindEnv * voice * (0.7 + 0.3 * white);
            }

            const double cut = (500.0 + 6500.0 * colSm * colSm) * std::sqrt (sf);
            switch (st.material)
            {
                case matSteel:
                {
                    double l = 0.0, r = 0.0;
                    // a blade through the air: a narrow band of noise, and a little of it sets the steel singing
                    const double edgeL = bp[0].run (white, gOf (cut * (0.7 + 0.6 * airSm)), 0.22), edgeR = bp[1].run (white2, gOf (cut * (0.73 + 0.6 * airSm)), 0.22);
                    const double feed = 0.0016 * air;
                    strikeModes (pulse + nl + grind * 0.11 + edgeL * feed, pulse + nr + grind * 0.11 + edgeR * feed, l, r);
                    outL += l * 0.9 + edgeL * air * 0.9; outR += r * 0.9 + edgeR * air * 0.9;
                    break;
                }
                case matStone:
                {
                    double l = 0.0, r = 0.0;
                    strikeModes (pulse + nl + grind * 0.45, pulse + nr + grind * 0.45, l, r);
                    // sand and gravel: noise broken into grains
                    if (rng.uni() < (180.0 + 900.0 * airSm) / sr) grainGate = rng.range (0.4, 1.0);
                    grainGate *= std::exp (-1.0 / (0.0035 * sr));
                    const double sandL = bp[0].run (white, gOf (cut * 0.6), 1.2), sandR = bp[1].run (white2, gOf (cut * 0.66), 1.2);
                    const double g = air * (0.15 + 1.6 * grainGate);
                    outL += l + sandL * g * 0.6 + grind * white * 0.12; outR += r + sandR * g * 0.6 + grind * white2 * 0.12;
                    break;
                }
                case matFlesh:
                {
                    double l = 0.0, r = 0.0;
                    strikeModes (pulse + nl, pulse + nr, l, r);
                    // a throat: two moving formants fed by the slips and the breath
                    const double open = 0.5 + 0.5 * voiceSm;
                    const double src = grind * 2.4 + (air * 0.5) * white;
                    const double f1 = bp[0].run (src, gOf (520.0 * sf * (0.6 + open) * std::sqrt (pitchRatio)), 0.25);
                    const double f2 = bp[1].run (src, gOf ((1150.0 + 900.0 * colSm) * sf), 0.3);
                    const double br = bp[2].run (white2, gOf (cut * 0.45), 0.9);
                    const double th = (f1 * 1.5 + f2 * 0.8) + br * air * 0.3;
                    // the wet slap: a band falling fast
                    double wet = 0.0;
                    if (squelch.env > 1.0e-4)
                    {
                        const double wob = 1.0 + 0.45 * std::sin (kTwoPi * flutterT);
                        flutterT += 23.0 / sr; if (flutterT >= 1.0) flutterT -= 1.0;
                        wet = bp[3].run (white, gOf (std::max (180.0, squelch.f * wob)), 0.18) * squelch.env * 1.8;
                        squelch.env *= squelch.decay; squelch.f *= squelch.ratio;
                    }
                    outL += l * 1.2 + th * 4.5 + wet; outR += r * 1.2 + th * 4.1 + wet * 0.9;
                    break;
                }
                default:
                {
                    // the roar: brown noise through a low-pass that follows the colour, shaken at the voice's pitch
                    brown = 0.996 * brown + white * 0.05;
                    const double want = 0.5 + 0.5 * rng.bip();
                    flutter += (want - flutter) * coef (0.004);
                    phase += 24.0 * pitchRatio / sr; if (phase >= 1.0) phase -= 1.0;
                    const double shake = 0.55 + 0.45 * std::sin (kTwoPi * phase) * (0.6 + 0.8 * (flutter - 0.5));
                    const double rf = (voice > air ? 320.0 * pitchRatio : 300.0 + 3200.0 * colSm * colSm) * sf;
                    const double k = 1.0 - std::exp (-kTwoPi * sk::clampd (rf, 40.0, sr * 0.45) / sr);
                    const double roarIn = brown * 1.6 + white * 0.12;
                    nLp += (roarIn - nLp) * k; nLp2 += (nLp - nLp2) * k;
                    const double roar = nLp2 * (air * 0.9 + voice * 1.5 * shake);
                    const double lick = bp[0].run (white2, gOf (cut), 1.0) * air * 0.35 * (0.4 + flutter);
                    outL += roar + lick; outR += roar * 0.9 - lick * 0.3 + bp[1].run (white, gOf (cut * 1.1), 1.0) * air * 0.3 * (0.4 + flutter);
                    // the ignition: a burst that opens upward and dies
                    if (burst.env > 1.0e-4)
                    {
                        burst.f += (burst.top - burst.f) * burst.up;
                        burst.top *= std::exp (-1.0 / (0.25 * sizeTime() * sr));
                        const double bk = 1.0 - std::exp (-kTwoPi * sk::clampd (burst.f, 60.0, sr * 0.45) / sr);
                        burst.rise = std::min (1.0, burst.rise + 1.0 / (0.004 * sr));
                        burst.l1 += (white - burst.l1) * bk; burst.l2 += (burst.l1 - burst.l2) * bk;
                        burst.r1 += (white2 - burst.r1) * bk; burst.r2 += (burst.r1 - burst.r2) * bk;
                        const double g = burst.env * burst.rise * 1.7;
                        outL += burst.l2 * g; outR += burst.r2 * g;
                        burst.env *= burst.decay;
                    }
                    break;
                }
            }
        }

        //------------------------------------------------------------------ your samples
        const float* slot (int k) const { return mem + (size_t) (k + 1) * (size_t) slotCap; }

        // the loaded sample nearest in colour; with Vary now and then the next nearest
        int pick (double colour)
        {
            int best = -1, next = -1; double bd = 1e9, nd = 1e9;
            for (int k = 0; k < kSamples; ++k)
            {
                if (inf[k].len <= 0) continue;
                const double d = std::abs (inf[k].colour - colour);
                if (d < bd) { next = best; nd = bd; best = k; bd = d; }
                else if (d < nd) { next = k; nd = d; }
            }
            if (next >= 0 && rng.uni() < 0.45 * st.vary) return next;
            return best;
        }

        void sampleHit (double amp, double colour, double jit)
        {
            if (inf == nullptr || mem == nullptr || st.samples <= 0.001) return;
            const int k = pick (colour);
            if (k < 0) return;
            Voice* v = nullptr;
            for (auto& c : voices) if (! c.on) { v = &c; break; }
            if (v == nullptr) { v = &voices[0]; for (auto& c : voices) if (c.gain < v->gain) v = &c; }
            v->on = true; v->slot = k; v->pos = 0.0; v->gain = amp * inf[k].gain;
            v->rate = sk::clampd (sizeFreq() * (1.0 + (jit - 1.0) * 0.7), 0.2, 4.0);
            const double a = 0.7853981633974483 + rng.bip() * 0.35 * st.vary;
            v->pl = std::cos (a) * 1.414; v->pr = std::sin (a) * 1.414;
        }

        static inline double readAt (const float* x, int len, double pos)
        {
            const int i = (int) pos;
            if (i < 0 || i + 1 >= len) return 0.0;
            const double f = pos - i;
            return x[i] + (x[i + 1] - x[i]) * f;
        }

        void sampleLayer (double& outL, double& outR)
        {
            for (auto& v : voices)
            {
                if (! v.on) continue;
                const int len = inf[v.slot].len;
                if (len <= 0 || v.pos >= len - 1) { v.on = false; continue; }
                // Ring shortens or keeps the tail
                const double tail = std::exp (-(v.pos / sr) / (0.08 + 4.0 * st.ring * st.ring * st.ring + 0.0001));
                const double s = readAt (slot (v.slot), len, v.pos) * v.gain * tail;
                v.pos += v.rate;
                outL += s * v.pl * 0.707; outR += s * v.pr * 0.707;
            }
            // air and voice: overlapping grains of the longest sample
            const double air = airSm * st.air, voice = voiceSm * st.voice;
            const double level = std::max (air, voice);
            grainClock -= 1.0;
            if (level > 0.01 && grainClock <= 0.0)
            {
                int k = -1;
                for (int i = 0; i < kSamples; ++i) if (inf[i].len > 0 && (k < 0 || inf[i].len > inf[k].len)) k = i;
                if (k >= 0)
                {
                    const int glen = (int) ((0.075 + 0.05 * std::max (0.0, st.size)) * sr);
                    grainClock = glen / 3.0;
                    for (auto& g : grains)
                        if (! g.on)
                        {
                            const bool v = voice >= air;
                            double rate = sizeFreq() * (v ? std::pow (sk::clampd (pitchSm / 150.0, 0.35, 4.0), st.follow) : 0.75 + 0.6 * colSm);
                            rate = sk::clampd (rate * (1.0 + rng.bip() * 0.05 * st.vary), 0.2, 4.0);
                            const double room = std::max (0.0, (double) inf[k].len - glen * rate - 2.0);
                            g.on = true; g.slot = k; g.age = 0; g.len = glen; g.rate = rate;
                            g.pos = room * sk::clampd ((v ? 0.3 : colSm) + rng.bip() * (0.08 + 0.25 * st.vary), 0.0, 1.0);
                            g.gain = inf[k].gain * 0.67;
                            const double a = 0.7853981633974483 + rng.bip() * 0.6;
                            g.pl = std::cos (a); g.pr = std::sin (a);
                            break;
                        }
                }
            }
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const int len = inf[g.slot].len;
                const double w = 0.5 - 0.5 * std::cos (kTwoPi * (g.age + 0.5) / g.len);
                const double s = readAt (slot (g.slot), len, g.pos) * w * g.gain * level;   // the grain breathes with the mouth
                g.pos += g.rate;
                outL += s * g.pl; outR += s * g.pr;
                if (++g.age >= g.len) g.on = false;
            }
        }

        double sr = 48000.0;
        Settings st;
        sk::Rng rng;
        sk::Yin yin;
        unsigned seedValue = 1u;
        bool dirty = true;
        int tuned = -1;
        double modeNorm = 1.0;

        // mouth
        double fe = 0, se = 0, prevX = 0, zc = 0, airSm = 0, voiceSm = 0, colSm = 0, pitchSm = 150, hitPeak = 0;
        double fastA = 0.01, fastR = 0.001, slowA = 0.001, slowR = 0.0001, smA = 0.003, smR = 0.0005;
        int holdoff = 0, wait = 0, waitLen = 1, hitCross = 0;
        long long since = 0;
        Meters meters;

        // material
        std::array<std::array<Mode, kModes>, 2> bank {};
        std::array<Click, 48> clicks {};
        std::array<Voice, 8> voices {};
        std::array<Grain, 8> grains {};
        std::array<Bp, 4> bp {};
        Excite exc;
        Burst burst;
        Thump thump;
        Squelch squelch;
        double nLp = 0, nLp2 = 0, brown = 0, phase = 0, grindEnv = 0, grindJit = 1.0, grainGate = 0, flutter = 0, flutterT = 0, grainClock = 0;

        const float* mem = nullptr;
        int slotCap = 0;
        const SampleInfo* inf = nullptr;
    };

    // A whole take, now (the editor's render thread): the mouth take through a fresh engine. samples: the four sample sounds (may be
    // empty). Fills L and R; false if cancelled or too short.
    inline bool renderTake (const float* x, int n, double sr, const float* prm, unsigned seed, const std::vector<std::vector<float>>& samples,
                            std::vector<float>& L, std::vector<float>& R, const std::atomic<bool>* cancel = nullptr)
    {
        if (x == nullptr || n < 256) return false;
        size_t cap = 1;
        for (auto& s : samples) cap = std::max (cap, s.size());
        std::vector<float> mem (cap * (size_t) kSlots, 0.0f);
        SampleInfo info[kSamples] {};
        for (size_t k = 0; k < samples.size() && k < (size_t) kSamples; ++k)
        {
            std::copy (samples[k].begin(), samples[k].end(), mem.begin() + (long) ((k + 1) * cap));
            info[k] = describe (samples[k].data(), (int) samples[k].size(), sr);
        }
        auto e = std::make_unique<Engine>();
        e->seed (seed); e->prepare (sr);
        const Settings s = Settings::from (prm);
        e->set (s);
        e->bind (mem.data(), (int) cap, info);
        const int tailMax = (int) (6.0 * sr), total = n + tailMax;
        L.clear(); R.clear(); L.reserve ((size_t) total); R.reserve ((size_t) total);
        int quiet = 0;
        for (int i = 0; i < total; ++i)
        {
            double l, r; e->process (i < n ? (double) x[i] : 0.0, l, r);
            l = softLimit (l * s.outG); r = softLimit (r * s.outG);
            L.push_back ((float) l); R.push_back ((float) r);
            if (i >= n) { quiet = std::abs (l) + std::abs (r) < 4.0e-4 ? quiet + 1 : 0; if (quiet > (int) (0.15 * sr)) break; }
            if ((i & 0x3fff) == 0 && cancel != nullptr && cancel->load()) return false;
        }
        const int fade = std::min ((int) L.size(), (int) (0.01 * sr));
        for (int i = 0; i < fade; ++i)
        {
            const float g = (float) i / (float) fade;
            L[L.size() - 1 - (size_t) i] *= g; R[R.size() - 1 - (size_t) i] *= g;
        }
        return true;
    }

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int SLOTS = kSlots;               // slot 0: the mouth take; 1..4: your samples
        static constexpr double kMaxSeconds = 20.0;

        struct View
        {
            Engine::Meters m;
            std::array<int, kSamples> sampleLen {};
            std::array<float, kSamples> sampleColour {};
            int memVersion = 0, captures = 0;
            bool hasTake = false, armed = false, recording = false, playing = false;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            capture.prepare (sr, kMaxSeconds);
            eng.seed (seed); eng.prepare (sr);
            prm.fill (0.0f);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            derive();
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            for (auto& i : info) i = SampleInfo();
            reset();
        }

        void reset() { eng.reset(); capture.reset(); playing = false; audPos = 0; }

        void regenerate (unsigned int s) { seed = s ? s : 1u; eng.seed (seed); eng.reset(); }
        void setOutput (sk::OutMode, double) {}
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return 0; }
        int maxLatencySamples() const { return 0; }

        void command (int c)
        {
            if (c == cmdArm) { playing = false; capture.toggle(); }
            else if (c == cmdPlay)
            {
                if (playing) { playing = false; return; }
                if (mMeta.size() < 3 || mMeta[0] < 256.0f || capture.recording) return;
                eng.reset();                               // the same take sounds the same each time
                audPos = 0; playing = true;
            }
        }

        // ---- your take and samples (saved with the session) ----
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
            for (int k = 0; k < kSamples; ++k)
                info[k] = describe (mAudio.data() + (size_t) (k + 1) * (size_t) cap,
                                    std::max (0, std::min (cap, (int) mMeta[(size_t) ((k + 1) * 3)])), sr);
            playing = false;
            eng.reset();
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
            double x = 0.5 * (inL + inR);
            if ((capture.armed || capture.recording) && capture.process (x, captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;
            if (playing)
            {   // the loaded take stands in for the track
                const int len = std::min ((int) mMeta[0], cap);
                if (audPos < len) x = (double) mAudio[(size_t) audPos++];
                else { x = 0.0; if (++audPos > len + (int) (3.0 * sr)) playing = false; }
            }
            eng.bind (mAudio.data(), cap, info);
            double l, r; eng.process (x, l, r);
            l = softLimit (l * cfg.outG); r = softLimit (r * cfg.outG);
            out[0] = std::isfinite (l) ? l : 0.0; out[1] = std::isfinite (r) ? r : 0.0;
            for (int k = 2; k < 8; ++k) out[k] = 0.0;
        }

        void fillView (View& v) const
        {
            v.m = eng.get();
            for (int k = 0; k < kSamples; ++k) { v.sampleLen[(size_t) k] = info[k].len; v.sampleColour[(size_t) k] = info[k].colour; }
            v.memVersion = memVersion; v.hasTake = mMeta.size() >= 3 && mMeta[0] >= 256.0f;
            v.armed = capture.armed; v.recording = capture.recording; v.playing = playing; v.captures = capture.captures;
        }

    private:
        void derive() { cfg = Settings::from (prm.data()); eng.set (cfg); }

        double sr = 48000.0;
        int cap = 0, memVersion = 0, audPos = 0;
        unsigned seed = 1u;
        std::array<float, kNumParams> prm {};
        std::vector<float> mAudio, mMeta;
        SampleInfo info[kSamples] {};
        Settings cfg;
        Engine eng;
        bool captureAllowed = true, playing = false;
        sk::Capture capture;
    };
}
