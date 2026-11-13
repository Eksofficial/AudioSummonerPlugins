#pragma once

// Sporedom DSP: the village (SporedomSim.h) is wired into an effect chain.
//
//   Nothing is heard of the village until it has built something: with no buildings the chain is the
//   input, delayed by 6 ms, and every building adds one effect that works only while somebody works
//   it (so a busy, happy village sounds fuller than an empty or sulking one).
//
//   Serial (changes your sound)               Parallel (added to it)
//     Mill     tape wobble (wow and flutter)     Well     echo, ping-pong, dark repeats
//     Farms    slow filter and tremolo           Tavern   a small warm room
//     Bakery   warmth: shelves and level-aware   Chapel   a long dark reverb with pre-delay
//              saturation                        Folk     farmers: slow grains of your sound,
//     Forge    crunch that only hits attacks              builders: soft taps
//     Market   width, and a chorus of chatter
//     Season   tone: spring bright, summer dry, autumn warm, winter dark (blended over the last
//              quarter of each season); reverb tails longer in autumn and winter
//     Mood     width, brightness and a little grit: cosy is wide and bright, gloomy narrow and dark
//
//   The village moves only while audio is loud enough to count (and Pause is off). Level Guard keeps
//   the serial part within a few dB of the input. The whole village is saved with the session.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SporedomParams.h"
#include "SporedomSim.h"
#include <atomic>
#include <cmath>
#include <string>
#include <vector>

namespace spdm
{
    struct Amounts
    {
        float well = 0, bakery = 0, market = 0, forge = 0, tavern = 0, tower = 0, mill = 0, farm = 0;   // 0..1
        float mood = 0;            // -1..1
        int season = 0;            // 0 spring .. 3 winter
        float seasonT = 0;         // 0..1 through the season
        float storm = 0, festival = 0;
    };

    //==========================================================================
    class Chain
    {
    public:
        static constexpr double kBaseMs = 6.0;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            base = (int) std::lround (kBaseMs * 0.001 * sr);
            for (int c = 0; c < 2; ++c)
            {
                vib[c].init (base * 3 + 32); cho[c].init ((int) (0.05 * sr)); echo[c].init ((int) (0.6 * sr));
            }
            pre.init ((int) (0.1 * sr));
            room.prepare (sr, 1.0, 4242u); hall.prepare (sr, 2.5, 777u);
            room.setDiffusion (0.5); hall.setDiffusion (0.6);
            kS = 1.0 - sk::timeCoef (0.020, sr);
            envA = sk::timeCoef (0.005, sr); envR = sk::timeCoef (0.200, sr);
            fastA = sk::timeCoef (0.001, sr); fastR = sk::timeCoef (0.030, sr); slowA = sk::timeCoef (0.030, sr); slowR = sk::timeCoef (0.250, sr);
            for (int c = 0; c < 2; ++c) { crunchHp[c].highpass (sr, 900.0, 0.7071); crunchLp[c].lowpass (sr, 5500.0, 0.7071); }
            hallHp[0].highpass (sr, 150.0, 0.7071); hallHp[1].highpass (sr, 150.0, 0.7071);
            reset();
            setAmounts (Amounts());
            for (int i = 0; i < kN; ++i) cur[i] = tgt[i];
        }

        void reset()
        {
            for (int c = 0; c < 2; ++c) { vib[c].clear(); cho[c].clear(); echo[c].clear(); warmLo[c].reset(); warmHi[c].reset(); toneLo[c].reset(); toneHi[c].reset(); farmLp[c].reset(); crunchHp[c].reset(); crunchLp[c].reset(); eSat[c] = 1.0e-4; efast[c] = eslow[c] = 0.0; fbLp[c] = 0.0; fbHp[c] = 0.0; }
            pre.clear(); room.reset(); hall.reset(); hallHp[0].reset(); hallHp[1].reset(); echoActive = 0;
            ph[0] = 0.0; ph[1] = 0.17; ph[2] = 0.31; ph[3] = 0.53; ph[4] = 0.07; ph[5] = 0.61; ph[6] = 0.29;
            counter = 0;
        }

        int baseDelay() const { return base; }
        const float* targets() const { return tgt; }

        // Called every 0.1 s of village time (and when something changes): recomputes the targets and the filters.
        void setAmounts (const Amounts& a)
        {
            // the season's tone, blended into the next season over its last quarter
            struct SeasonTone { double low, high, rev; };
            static const SeasonTone st[4] = { { 0.0, 1.2, 0.9 }, { -0.5, 1.6, 0.7 }, { 1.6, -1.2, 1.15 }, { 0.8, -3.2, 1.3 } };
            const double w = sk::clampd ((a.seasonT - 0.75) / 0.25, 0.0, 1.0), ww = w * w * (3.0 - 2.0 * w);
            const SeasonTone& s0 = st[a.season & 3]; const SeasonTone& s1 = st[(a.season + 1) & 3];
            double low = s0.low + (s1.low - s0.low) * ww, high = s0.high + (s1.high - s0.high) * ww, rev = s0.rev + (s1.rev - s0.rev) * ww;
            const double mood = a.mood < -1.0f ? -1.0 : (a.mood > 1.0f ? 1.0 : (double) a.mood);
            high += mood * 3.0 + (a.festival > 0.5f ? 1.0 : 0.0);
            if (a.storm > 0.5f) rev *= 1.4;

            tgt[kWell] = a.well; tgt[kBakery] = a.bakery;
            tgt[kMarket] = a.market * (a.festival > 0.5f ? 1.5f : 1.0f);
            tgt[kForge] = a.forge; tgt[kTavern] = a.tavern; tgt[kTower] = a.tower; tgt[kMill] = a.mill; tgt[kFarm] = a.farm;
            tgt[kWidth] = (float) (1.0 + 0.25 * mood);
            tgt[kGrit] = (float) (mood < 0.0 ? -mood * 0.25 : 0.0);
            tgt[kRev] = (float) rev;
            for (int i = 0; i < 8; ++i) tgt[i] = tgt[i] < 0.0f ? 0.0f : (tgt[i] > 1.5f ? 1.5f : tgt[i]);

            for (int c = 0; c < 2; ++c)
            {
                warmLo[c].lowShelf (sr, 180.0, 2.5 * std::fmin (1.0f, a.bakery));
                warmHi[c].highShelf (sr, 7000.0, -1.6 * std::fmin (1.0f, a.bakery));
                toneLo[c].lowShelf (sr, 150.0, low);
                toneHi[c].highShelf (sr, 6500.0, high);
            }
            room.set (0.30, 0.45 + 0.25 * (rev - 0.7), 5500.0, 0.5);
            hall.set (1.3, 3.2 * rev, 3600.0, 1.0);
        }

        inline void process (double inL, double inR, double& oL, double& oR, double& sendL, double& sendR)
        {
            for (int i = 0; i < kN; ++i) cur[i] += (tgt[i] - cur[i]) * kS;
            const double t = 1.0 / sr;
            for (int i = 0; i < 7; ++i) { ph[i] += kRate[i] * t; if (ph[i] >= 1.0) ph[i] -= 1.0; }

            // mill: tape wobble (wow 0.6 Hz and flutter 4.8 Hz) around a fixed 6 ms
            vib[0].push (inL); vib[1].push (inR);
            const double depth = cur[kMill] * 0.0018 * sr;
            const double mL = (std::sin (sk::twoPi * ph[0]) + 0.3 * std::sin (sk::twoPi * ph[1])) * (1.0 / 1.3);
            const double mR = (std::sin (sk::twoPi * (ph[0] + 0.25)) + 0.3 * std::sin (sk::twoPi * (ph[1] + 0.37))) * (1.0 / 1.3);
            double l = vib[0].read (base + depth * mL), r = vib[1].read (base + depth * mR);

            // farms: a slow low-pass swell and a hint of tremolo. The filter always runs (its state must be warm when the first
            // farm opens) and is blended in, so there is no start-up transient
            if (counter == 0)
            {
                const double fc = sk::clampd (18000.0 - cur[kFarm] * 9000.0 * (0.5 + 0.5 * std::sin (sk::twoPi * ph[2])), 3000.0, 0.45 * sr);
                farmLp[0].lowpass (sr, fc, 0.6); farmLp[1].lowpass (sr, fc, 0.6);
            }
            counter = (counter + 1) & 31;
            const double fb = std::fmin (1.0, cur[kFarm] * 20.0), trem = 1.0 + 0.07 * cur[kFarm] * std::sin (sk::twoPi * ph[3]);
            l = (l + fb * (farmLp[0].process (l) - l)) * trem; r = (r + fb * (farmLp[1].process (r) - r)) * trem;

            // bakery: warm shelves (always running; at 0 dB they are the identity) and saturation scaled to the signal's own level
            l = warmHi[0].process (warmLo[0].process (l)); r = warmHi[1].process (warmLo[1].process (r));
            {
                const double e = std::fmax (1.0e-4, std::fmax (envf (l, 0), envf (r, 1)));
                if (cur[kBakery] > 1.0e-3)
                {
                    const double d = 1.0 + 2.2 * cur[kBakery], k = 0.7 * cur[kBakery];
                    l += k * (e * std::tanh (d * l / e) / std::tanh (d) - l); r += k * (e * std::tanh (d * r / e) / std::tanh (d) - r);
                }
            }

            // forge: crunch that only hits on attacks (the gloomy mood keeps a little under it all the time)
            {
                const double aL = std::fabs (l), aR = std::fabs (r), a = std::fmax (aL, aR);
                efast[0] = a > efast[0] ? fastA * efast[0] + (1 - fastA) * a : fastR * efast[0] + (1 - fastR) * a;
                eslow[0] = a > eslow[0] ? slowA * eslow[0] + (1 - slowA) * a : slowR * eslow[0] + (1 - slowR) * a;
                const double tr = sk::clampd (1.5 * (efast[0] / (eslow[0] + 1.0e-5) - 1.0), 0.0, 1.0);
                const double amount = cur[kForge] * (0.2 + 0.8 * tr) + cur[kGrit];
                if (amount > 1.0e-3)
                {
                    const double e = std::fmax (efast[0], 1.0e-5);
                    const double cl = crunchLp[0].process (sk::clampd (4.0 * crunchHp[0].process (l) / e, -1.0, 1.0)) * e * 0.55, cr = crunchLp[1].process (sk::clampd (4.0 * crunchHp[1].process (r) / e, -1.0, 1.0)) * e * 0.55;
                    l += amount * 0.7 * cl; r += amount * 0.7 * cr;
                }
                else { crunchLp[0].process (crunchHp[0].process (l)); crunchLp[1].process (crunchHp[1].process (r)); }
            }

            // market: width, and a chorus of chatter
            {
                cho[0].push (l); cho[1].push (r);
                const double mk = cur[kMarket];
                const double m = 0.5 * (l + r), s = 0.5 * (l - r) * cur[kWidth] * (1.0 + 0.8 * mk);
                l = m + s; r = m - s;
                if (mk > 1.0e-3)
                {
                    const double tl = cho[0].read ((0.014 + 0.003 * std::sin (sk::twoPi * ph[4])) * sr), tr = cho[1].read ((0.019 + 0.003 * std::sin (sk::twoPi * ph[5])) * sr);
                    l += 0.3 * mk * tl; r += 0.3 * mk * tr;
                }
            }

            // season and mood tone
            l = toneHi[0].process (toneLo[0].process (l)); r = toneHi[1].process (toneLo[1].process (r));
            oL = l; oR = r;

            // the parallel part
            double wl = 0.0, wr = 0.0;
            if (cur[kWell] > 1.0e-3 || echoActive > 0)
            {
                const double dl = 0.31 * sr, dr = 0.43 * sr;
                const double yL = echo[0].read (dl), yR = echo[1].read (dr);
                const double fl = filt (yR, 0), fr = filt (yL, 1);
                echo[0].push (l + 0.38 * fl); echo[1].push (r + 0.38 * fr);
                wl += 0.45 * cur[kWell] * yL; wr += 0.45 * cur[kWell] * yR;
                echoActive = cur[kWell] > 1.0e-3 ? (int) (4.0 * sr) : echoActive - 1;
            }
            else { echo[0].push (0.0); echo[1].push (0.0); }
            const double mono = 0.5 * (l + r);
            double rl, rr;
            room.process (mono * 0.5, rl, rr);
            wl += 0.5 * cur[kTavern] * rl; wr += 0.5 * cur[kTavern] * rr;
            pre.push (mono * 0.5);
            double hl, hr;
            hall.process (pre.read (0.035 * sr), hl, hr);
            hl = hallHp[0].process (hl); hr = hallHp[1].process (hr);
            wl += 0.55 * cur[kTower] * hl; wr += 0.55 * cur[kTower] * hr;
            sendL = wl; sendR = wr;
        }

    private:
        enum { kWell, kBakery, kMarket, kForge, kTavern, kTower, kMill, kFarm, kWidth, kGrit, kRev, kN };
        static constexpr double kRate[7] = { 0.6, 4.8, 0.11, 0.27, 0.23, 0.31, 0.0 };

        inline double envf (double x, int c)
        {
            const double a = std::fabs (x);
            eSat[c] = a > eSat[c] ? envA * eSat[c] + (1 - envA) * a : envR * eSat[c] + (1 - envR) * a;
            return eSat[c];
        }
        inline double filt (double x, int c)   // the echo's repeats: a little dark and without rumble
        {
            fbLp[c] += 0.35 * (x - fbLp[c]);
            fbHp[c] += 0.02 * (fbLp[c] - fbHp[c]);
            return fbLp[c] - fbHp[c];
        }

        double sr = 48000.0, kS = 0.001, envA = 0.99, envR = 0.999, fastA = 0.9, fastR = 0.99, slowA = 0.99, slowR = 0.999;
        int base = 288, counter = 0, echoActive = 0;
        sk::Ring vib[2], cho[2], echo[2], pre;
        sk::Fdn8 room, hall;
        sk::Biquad warmLo[2], warmHi[2], toneLo[2], toneHi[2], farmLp[2], crunchHp[2], crunchLp[2], hallHp[2];
        double ph[7] = {}, eSat[2] = { 1e-4, 1e-4 }, efast[2] = {}, eslow[2] = {}, fbLp[2] = {}, fbHp[2] = {};
        float cur[kN] = {}, tgt[kN] = {};
    };

    //==========================================================================
    // The villagers' own sounds: farmers play slow grains of your sound, builders tap.
    class Folk
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate; ring.assign ((size_t) (6.0 * sr), 0.0f); wp = 0;
            for (auto& g : gr) g.on = false;
            for (auto& t : tk) t.on = false;
            envC = sk::timeCoef (0.2, sr); rng = 0x1234567u; env = 0.0;
        }
        void reset() { std::fill (ring.begin(), ring.end(), 0.0f); for (auto& g : gr) g.on = false; for (auto& t : tk) t.on = false; env = 0.0; }
        void setCounts (int farmers, int builders, int pop) { rate = 0.12 * farmers + 0.02 * pop; tickRate = 1.6 * builders; }
        void setLevel (double l) { level = l; }

        inline void process (double inL, double inR, double& oL, double& oR)
        {
            const double m = 0.5 * (inL + inR);
            ring[(size_t) wp] = (float) m; wp = (wp + 1) % (int) ring.size();
            const double a = std::fabs (m); env = a > env ? 0.9 * env + 0.1 * a : envC * env + (1.0 - envC) * a;
            oL = oR = 0.0;
            if (level <= 1.0e-4) { for (auto& g : gr) g.on = false; for (auto& t : tk) t.on = false; return; }
            if (rate > 0.0 && uni() < level * rate / sr) spawnGrain();
            if (tickRate > 0.0 && uni() < level * tickRate / sr) spawnTick();
            const int n = (int) ring.size();
            for (auto& g : gr)
            {
                if (! g.on) continue;
                const double u = g.age / g.len, w = 0.5 - 0.5 * std::cos (sk::twoPi * u);
                double rp = (double) wp - g.behind + g.age * g.pitch; while (rp < 0.0) rp += n; while (rp >= n) rp -= n;
                const int i0 = (int) rp, i1 = (i0 + 1) % n; const double fr = rp - i0;
                const double x = (ring[(size_t) i0] * (1.0 - fr) + ring[(size_t) i1] * fr) * w * 0.8 * level;
                oL += x * g.gl; oR += x * g.gr;
                if (++g.age >= g.len) g.on = false;
            }
            for (auto& t : tk)
            {
                if (! t.on) continue;
                const double x = std::sin (t.phase) * t.amp * level; t.phase += t.inc; t.amp *= t.decay;
                oL += x * t.gl; oR += x * t.gr;
                if (t.amp < 1.0e-5) t.on = false;
            }
        }

    private:
        struct Grain { bool on = false; double age = 0, len = 1, behind = 1, pitch = 1, gl = 0.7, gr = 0.7; };
        struct Tick { bool on = false; double phase = 0, inc = 0, amp = 0, decay = 0.99, gl = 0.7, gr = 0.7; };
        uint32_t rng = 1u;
        float uni() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng >> 8) * (1.0f / 16777216.0f); }
        void spawnGrain()
        {
            for (auto& g : gr) if (! g.on)
            {
                static const double pitches[6] = { 0.5, 0.5, 0.75, 1.0, 1.0, 1.5 };
                g.pitch = pitches[(size_t) (uni() * 6.0f) % 6u]; g.len = (0.5 + 0.7 * uni()) * sr; g.behind = g.len * g.pitch + (0.2 + 2.5 * uni()) * sr;
                if (g.behind > 5.5 * sr) g.behind = 5.5 * sr;
                g.age = 0.0; const double pan = uni(); g.gl = std::cos (pan * 1.5708); g.gr = std::sin (pan * 1.5708); g.on = true; return;
            }
        }
        void spawnTick()
        {
            for (auto& t : tk) if (! t.on)
            {
                t.phase = 0.0; t.inc = sk::twoPi * (1300.0 + 1500.0 * uni()) / sr; t.amp = env * 0.5; t.decay = std::exp (-1.0 / (0.012 * sr));
                const double pan = uni(); t.gl = std::cos (pan * 1.5708); t.gr = std::sin (pan * 1.5708); t.on = t.amp > 1.0e-5; return;
            }
        }
        double sr = 48000.0, rate = 0.0, tickRate = 0.0, level = 0.0, env = 0.0, envC = 0.999;
        std::vector<float> ring; int wp = 0;
        Grain gr[12]; Tick tk[8];
    };

    //==========================================================================
    struct StagedFlag   // copyable (the kit copies engines), unlike a bare atomic
    {
        std::atomic<bool> v { false };
        StagedFlag() = default;
        StagedFlag (const StagedFlag& o) { v.store (o.v.load()); }
        StagedFlag& operator= (const StagedFlag& o) { v.store (o.v.load()); return *this; }
    };

    class Dsp
    {
    public:
        struct View
        {
            spd::View sim;
            float level = 0;
            float amounts[8] = {};
            bool active = false, paused = false;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            chain.prepare (sr); folk.prepare (sr); limiter.prepare (sr);
            const int base = chain.baseDelay();
            dryBuf.assign ((size_t) (2 * base), 0.0); dryPos = 0;
            kM = 1.0 - sk::timeCoef (0.020, sr);
            envC = sk::timeCoef (0.150, sr); envA = sk::timeCoef (0.005, sr);
            guardC = sk::timeCoef (0.400, sr); pwrC = sk::timeCoef (0.400, sr);
            dirty = true; primed = false;
            reset();
        }

        // (the village is not reset here: only the sound's own state)
        void reset()
        {
            chain.reset(); folk.reset(); limiter.reset();
            std::fill (dryBuf.begin(), dryBuf.end(), 0.0); dryPos = 0;
            level = 0.0; active = false; acc = 0.0; stepPeak = 0.0f; pIn = pSer = 1.0e-9; guard = 1.0; cMix = tMix; cOut = tOut;
            applyTargets();
        }

        int getLatencySamples() const { return chain.baseDelay() + limiter.latency(); }

        void setOutput (sk::OutMode, double) {}
        // a new seed is a new village
        void regenerate (unsigned int seed) { sim.reset (seed); acc = 0.0; applyTargets(); }
        void command (int c)
        {
            if (c == cmdCalm) sim.calm();
            applyTargets();
        }

        void setParams (const float* v)
        {
            if (stagedReady.v.load (std::memory_order_acquire))
            {
                sim.adopt (staged);
                stagedReady.v.store (false, std::memory_order_release);
                applyTargets();
            }
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            in.growth = v[pGrowth] / 100.0; in.seasonLen = v[pSeason] * 60.0; in.lean = v[pLean] / 100.0f;
            paused = v[pPause] > 0.5f; guardOn = v[pGuard] > 0.5f;
            tMix = v[pMix] / 100.0; tOut = sk::dbToLin (v[pOutput]);
            folk.setLevel (v[pFolk] / 100.0);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            if (! primed) { cMix = tMix; cOut = tOut; primed = true; }
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // does the audio count? (about -58 dB, with hysteresis); only then does the village's time move
            const double pk = std::fmax (std::fabs (inL), std::fabs (inR));
            level = pk > level ? envA * level + (1.0 - envA) * pk : envC * level + (1.0 - envC) * pk;
            if (! active && level > 0.0015) active = true; else if (active && level < 0.0008) active = false;
            if ((float) pk > stepPeak) stepPeak = (float) pk;
            if (active && ! paused)
            {
                acc += 1.0 / sr;
                while (acc >= spd::kDt)
                {
                    acc -= spd::kDt;
                    in.peak = stepPeak > 1.0f ? 1.0f : stepPeak; stepPeak = 0.0f;
                    sim.step (in);
                    applyTargets();
                }
            }

            double sl, sr2, snL, snR;
            chain.process (inL, inR, sl, sr2, snL, snR);

            // the dry path matches the chain's fixed delay, so a Mix of 0 is the input exactly
            const int n = (int) dryBuf.size() / 2;
            const int rp = dryPos;                        // the oldest sample is the one to be overwritten
            const double dl = dryBuf[(size_t) (2 * rp)], dr = dryBuf[(size_t) (2 * rp + 1)];
            dryBuf[(size_t) (2 * rp)] = inL; dryBuf[(size_t) (2 * rp + 1)] = inR;
            if (++dryPos >= n) dryPos = 0;

            double fl, fr;
            folk.process (inL, inR, fl, fr);

            // Level Guard: the serial part stays within a few dB of the input's loudness
            pIn += (0.5 * (dl * dl + dr * dr) - pIn) * (1.0 - pwrC);
            pSer += (0.5 * (sl * sl + sr2 * sr2) - pSer) * (1.0 - pwrC);
            double gt = 1.0;
            if (guardOn && pSer > 1.0e-9) gt = sk::clampd (std::sqrt ((pIn + 1.0e-12) / (pSer + 1.0e-12)), 0.7, 1.4);
            guard += (gt - guard) * (1.0 - guardC);

            cMix += (tMix - cMix) * kM; cOut += (tOut - cOut) * kM;
            // above 70% the serial part (your own sound, changed) fades out, so at 100% only what the village adds is heard
            const double q = sk::clampd ((cMix - 0.7) / 0.3, 0.0, 1.0), sg = 1.0 - q * q * (3.0 - 2.0 * q);
            double io[2] = { (dl * (1.0 - cMix) + (sl * guard * sg + snL + fl) * cMix) * cOut, (dr * (1.0 - cMix) + (sr2 * guard * sg + snR + fr) * cMix) * cOut };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
        }

        void fillView (View& vw) const
        {
            sim.fillView (vw.sim);
            vw.level = (float) std::fmin (1.0, level * 4.0);
            const float* t = chain.targets();
            for (int i = 0; i < 8; ++i) vw.amounts[i] = t[i];
            vw.active = active; vw.paused = paused;
        }

        // The village is saved with the session. loadExtra() runs on the message thread: it parses (allocating)
        // and stages; the audio thread takes the staged village in at its next setParams() without allocating.
        std::string saveExtra() const { return stagedReady.v.load (std::memory_order_acquire) ? spd::Sim::encode (staged) : sim.save(); }
        bool loadExtra (const std::string& t)
        {
            if (stagedReady.v.load (std::memory_order_acquire)) return false;
            spd::State n;
            if (! spd::Sim::parse (t, n)) return false;
            staged = n;
            stagedReady.v.store (true, std::memory_order_release);
            return true;
        }

        const spd::Sim& village() const { return sim; }
        spd::Sim& village() { return sim; }
        const Amounts& amounts() const { return amt; }
        const float* chainTargets() const { return chain.targets(); }

    private:
        void applyTargets()
        {
            const spd::State& s = sim.state(); const auto& o = s.out.v;
            amt.well = o[spd::oWell]; amt.bakery = o[spd::oBakery]; amt.market = 0.6f * o[spd::oStall] + 0.4f * o[spd::oStore];
            amt.forge = o[spd::oForge]; amt.tavern = o[spd::oTavern]; amt.tower = o[spd::oTower]; amt.mill = o[spd::oMill]; amt.farm = o[spd::oFarm];
            amt.mood = o[spd::oMood]; amt.season = s.out.season; amt.seasonT = s.out.seasonT; amt.storm = o[spd::oStorm]; amt.festival = o[spd::oFestival];
            chain.setAmounts (amt);
            int farmers = 0, builders = 0, pop = 0;
            for (const auto& v : s.v) if (v.alive)
            {
                ++pop;
                if (v.task == spd::tWork && v.job == spd::jFarmer) ++farmers;
                if (v.task == spd::tWork && v.job == spd::jBuilder) ++builders;
            }
            folk.setCounts (farmers, builders, pop);
        }

        double sr = 48000.0, kM = 0.001, envC = 0.999, envA = 0.99, guardC = 0.9999, pwrC = 0.9999;
        bool dirty = true, primed = false, active = false, paused = false, guardOn = true;
        std::array<float, kNumParams> last {};
        spd::Sim sim;
        spd::In in;
        Amounts amt;
        Chain chain;
        Folk folk;
        sk::Limiter limiter;
        std::vector<double> dryBuf;
        int dryPos = 0;
        double level = 0.0, acc = 0.0, pIn = 1e-9, pSer = 1e-9, guard = 1.0, tMix = 0.6, cMix = 0.6, tOut = 1.0, cOut = 1.0;
        float stepPeak = 0.0f;
        spd::State staged;
        StagedFlag stagedReady;
    };
}
