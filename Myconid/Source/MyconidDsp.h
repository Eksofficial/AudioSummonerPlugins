#pragma once

// Myconid DSP: the Myconid Sovereign and the Underdark fungal spore network.
// Plain C++ (no JUCE), so it builds in the offline test harness.
//
//   Spore cloud  - the heart: your sound is recorded into a 4 second memory and
//                  released as up to 64 grains ("spores"), each with its own
//                  pitch, direction, length and tone. The Spore Type (caste)
//                  decides what a spore is:
//                    Rapport      clean echoes of you
//                    Pacifying    slow, dark, an octave down
//                    Hallucinogen detuned, drifting, now and then a fifth
//                    Animating    backwards and bright, in octaves
//                  Puff Ejection decides what releases them: your transients,
//                  the Fairy Ring pattern (host tempo), a random swarm or a
//                  steady drone. Clicking the map sows a puff too.
//   Fairy Ring   - a 4..16 step pattern with swing, locked to host tempo
//                  (free-runs at the host tempo while stopped).
//   Sovereign    - the body: a cap resonance (Cap Size) on your own sound, then
//                  Pacify (a real transient melter), Phantasm (stereo detune).
//   Rapport      - 8 hyphae in a lattice of prime-ish delays, fed by you and by
//                  the spores, with cavity resonators tuned to your pitch.
//   Melding      - a pitch-tracked (YIN) drone choir that only sings while you do.
//   Rot          - uneven saturation, tape wow/flutter and crumbling dropouts.
//   Taint        - wavefolding, a sub-octave ring mod and stumbling stutters.
//   Bloom        - octave-up shimmer feeding back.
//   Vortex       - everything spatial orbits the listener.
//   Animating Echo - ghosts of what you played, backwards, pitched, fading.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "MyconidParams.h"
#include <array>
#include <algorithm>
#include <cmath>

namespace myc
{
    // DC blocker / 1-pole high-pass (c = lpCoef(hz)).
    struct Hp1
    {
        double c = 0.0, s = 0.0;
        inline double process (double x) { s = c * s + (1.0 - c) * x; return x - s; }
    };

    // One-pole parameter smoother.
    struct Sm
    {
        double v = 0.0;
        inline double step (double t, double k) { v += (t - v) * k; return v; }
    };

    // Pitch tracker: YIN on a ~12 kHz decimated copy.
    struct Tracker
    {
        static constexpr int N = 1024, W = 512;

        void prepare (double sr)
        {
            dec = std::max (1, (int) std::lround (sr / 12000.0));
            dsr = sr / dec;
            minLag = std::max (2, (int) (dsr / 650.0));
            maxLag = std::min (N - W - 2, (int) (dsr / 35.0));
            reset();
        }
        void reset()
        {
            buf.fill (0.0f); pos = 0; acc = 0; accSum = 0.0; hop = 0;
            f0 = 0.0; conf = 0.0; voiced = false;
        }
        inline void push (double x)
        {
            accSum += x;
            if (++acc >= dec)
            {
                buf[(size_t) pos] = (float) (accSum / dec);
                pos = (pos + 1) & (N - 1);
                acc = 0; accSum = 0.0;
                if (++hop >= 320) { hop = 0; analyse(); }
            }
        }

        double f0 = 0.0, conf = 0.0;
        bool voiced = false;

    private:
        void analyse()
        {
            const int len = W + maxLag;
            double e = 0.0;
            for (int j = 0; j < len; ++j)
            {
                x[(size_t) j] = buf[(size_t) ((pos - len + j) & (N - 1))];
                if (j < W) e += x[(size_t) j] * x[(size_t) j];
            }
            if (e / W < 2.0e-6) { voiced = false; return; }

            double running = 0.0;
            cmnd[0] = 1.0;
            for (int t = 1; t <= maxLag; ++t)
            {
                double d = 0.0;
                for (int j = 0; j < W; ++j) { const double df = x[(size_t) j] - x[(size_t) (j + t)]; d += df * df; }
                running += d;
                cmnd[(size_t) t] = running > 1.0e-12 ? d * t / running : 1.0;
            }
            int best = -1;
            for (int t = minLag; t < maxLag; ++t)
                if (cmnd[(size_t) t] < 0.18)
                {
                    best = t;
                    while (best + 1 < maxLag && cmnd[(size_t) (best + 1)] < cmnd[(size_t) best]) ++best;
                    break;
                }
            if (best < 0) { voiced = false; return; }

            double tau = best;
            if (best > 1 && best < maxLag)
            {
                const double a = cmnd[(size_t) (best - 1)], b = cmnd[(size_t) best], c = cmnd[(size_t) (best + 1)];
                const double den = a - 2.0 * b + c;
                if (std::abs (den) > 1.0e-9) tau += sk::clampd (0.5 * (a - c) / den, -1.0, 1.0);
            }
            const double f = dsr / tau;
            conf = 1.0 - cmnd[(size_t) best];
            if (f >= 35.0 && f <= 650.0 && conf > 0.8)
            {
                f0 = voiced && f0 > 0.0 ? f0 + (f - f0) * 0.5 : f;
                voiced = true;
            }
            else voiced = false;
        }

        std::array<float, N> buf {};
        std::array<float, N> x {};
        std::array<double, N> cmnd {};
        int pos = 0, acc = 0, hop = 0, dec = 4, minLag = 18, maxLag = 340;
        double accSum = 0.0, dsr = 12000.0;
    };

    class Dsp
    {
    public:
        static constexpr int kNodes = 8, kGrains = 64, kPend = 192, kEvents = 16;

        struct GrainEv { float az = 0.0f, pitch = 1.0f, amp = 0.0f, size = 0.0f; int caste = 0, kind = 0; };   // kind 1 = ghost

        struct View
        {
            float level = 0.0f, inLevel = 0.0f;
            float capPulse = 0.0f, meldEnergy = 0.0f, bloomGlow = 0.0f, rotAmount = 0.0f, taint = 0.0f;
            std::array<float, kNodes> node {};
            int step = 0, steps = 16, hits = 0;
            float stepPulse = 0.0f, beatPhase = 0.0f;
            bool playing = false;
            double bpm = 120.0, ppq = 0.0;
            float f0 = 0.0f;
            bool voiced = false;
            float vortexAngle = 0.0f, vortexAmount = 0.0f;
            float stumble = 0.0f, echoPulse = 0.0f, dropout = 0.0f;
            int activeGrains = 0;
            int grainSerial = 0;
            std::array<GrainEv, kEvents> grains {};
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            inRing.init ((int) (sr * 4.0));
            for (auto& r : nodeRing) r.init ((int) (sr * 0.4));
            for (auto& r : halluRing) r.init ((int) (sr * 0.15));
            for (auto& r : rotRing) r.init ((int) (sr * 0.05));
            for (auto& r : stutRing) r.init ((int) (sr * 0.25));
            shimRing.init ((int) (sr * 0.2));

            for (auto& s : halluShift) s.setWindow (0.045 * sr);
            shimShift[0].setWindow (0.040 * sr);
            shimShift[1].setWindow (0.048 * sr);
            shimShift[0].setCents (1200.0);
            shimShift[1].setCents (1203.0);

            static constexpr double kPrimes[kNodes] = { 0.0173, 0.0231, 0.0293, 0.0371, 0.0433, 0.0531, 0.0617, 0.0719 };
            for (int i = 0; i < kNodes; ++i) nodeRatio[(size_t) i] = kPrimes[i] / 0.035;

            tracker.prepare (sr);
            spatial.prepare (sr);
            reverb.prepare (sr, 2.5, 99991u);
            limiter.prepare (sr);

            envFast.set (sr, 0.001, 0.03);
            envSlow.set (sr, 0.02, 0.25);
            envPF.set (sr, 0.0005, 0.015);
            envPS.set (sr, 0.025, 0.18);
            envCap.set (sr, 0.002, 0.25);
            envMeld.set (sr, 0.04, 0.8);
            envOut.set (sr, 0.005, 0.2);
            envInView.set (sr, 0.005, 0.2);

            shimLpC = sk::lpCoef (9500.0, sr);
            shimHpC = sk::lpCoef (350.0, sr);
            dcC = sk::lpCoef (12.0, sr);
            reset();
        }

        void reset()
        {
            inRing.clear();
            for (auto& r : nodeRing) r.clear();
            for (auto& r : halluRing) r.clear();
            for (auto& r : rotRing) r.clear();
            for (auto& r : stutRing) r.clear();
            shimRing.clear();
            tracker.reset();
            reverb.reset();
            limiter.reset();
            for (auto& b : capBp) b.reset();
            for (auto& ch : moss) for (auto& b : ch) b.reset();
            mossLp.fill (0.0);
            nodeLp.fill (0.0); nodeHp.fill (0.0);
            for (auto& b : cavBp) b.reset();
            for (auto& g : grains) g.on = false;
            nPend = 0;
            envFast.v = envSlow.v = envPF.v = envPS.v = envCap.v = envMeld.v = envOut.v = envInView.v = 0.0;
            pacGain = 1.0; dropG = 1.0; dropLeft = 0; dropNext = (int) (sr * 2.0);
            stumbleLeft = 0; stumbleBlend = 0.0; stumbleNext = (int) (sr * 1.5);
            shimFb = 0.0; shimLpS = shimHpS = 0.0;
            dcS.fill (0.0); rotLpS.fill (0.0); taintLpS.fill (0.0);
            nodeAct.fill (0.0f);
            meldF = 55.0; meldPh.fill (0.0); meldLp.fill (0.0);
            vortexAngle = 0.0; rmPh = 0.0;
            lastFired = -1000000000L; step = 0; stepPulse = 0.0; echoPulse = 0.0; ghostHold = 0; holdoff = 0;
            swarmAcc = 0.0; droneAcc = 0.0; capPulseNow = 0.0f;
            outLvl = 0.0; inLvl = 0.0; lastCloud = 0.0;
            snap = true;
            ctl = 0;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void command (int c) { if (c == 0) puff (0.9, 0.0, false); }

        void event (int type, float a, float b, float)
        {
            if (type == 0)   // a click on the map: a = direction -1..1, b = strength 0..1
            {
                forcedAz = sk::clampd ((double) a, -1.0, 1.0) * sk::pi * 0.5;
                puff (sk::clampd ((double) b, 0.2, 1.0), 0.0, true);
                forcedAz = 0.0;
            }
        }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); snap = true; }
        }

        void regenerate (unsigned int seed) { rng.seed (seed); }

        void setTransport (double hostBpm, double hostPpq, bool hostPlaying)
        {
            bpm = hostBpm > 20.0 && hostBpm < 360.0 ? hostBpm : 120.0;
            ppq = hostPpq;
            playing = hostPlaying;
        }

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) params[(size_t) i] = v[i];
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }

            const double monoIn = 0.5 * (inL + inR);
            inRing.push (monoIn);
            tracker.push (monoIn);

            const double fastE = envFast.process (monoIn), slowE = envSlow.process (monoIn);
            const double inEnv = envInView.process (monoIn);

            // ---- the clock (the Fairy Ring) ----
            double pq;
            if (playing) pq = ppq;
            else { selfPpq += (bpm / 60.0) / sr; pq = selfPpq; }
            {
                const double posRaw = pq / stepQ;
                const long k = (long) std::floor (posRaw);
                beatPhase = (float) (posRaw - (double) k);
                if (k != lastFired)
                {
                    const double off = (k & 1) ? swingAmt * 0.5 : 0.0;
                    if (posRaw - (double) k >= off)
                    {
                        lastFired = k;
                        const int n = std::max (4, (int) std::lround (params[pSteps]));
                        step = (int) (((k % n) + n) % n);
                        stepPulse = 1.0;
                        if (puffMode == 1 && params[(size_t) (pStep0 + step)] > 0.5)
                            puff ((step % 4 == 0) ? 1.0 : 0.78, 0.0, false);
                    }
                }
                stepPulse *= 0.99965;
            }
            curPq = pq;

            // ---- what releases spores ----
            if (holdoff > 0) --holdoff;
            if (puffMode == 0)
            {
                if (holdoff == 0 && fastE > slowE * 2.2 && fastE > 0.02)
                {
                    puff (sk::clampd (fastE * 3.5, 0.3, 1.0), 0.0, false);
                    holdoff = (int) (0.07 * sr);
                }
            }
            else if (puffMode == 2)
            {
                swarmAcc += swarmRate / sr;
                if (swarmAcc >= 1.0 && rng.uni() < 0.5) { swarmAcc -= 1.0; scheduleGrain (0, 0.7 + 0.3 * rng.uni(), 0.0, false); }
                else if (swarmAcc >= 1.0) swarmAcc -= 1.0;
            }
            else if (puffMode == 3)
            {
                droneAcc += droneRate / sr;
                if (droneAcc >= 1.0) { droneAcc -= 1.0; scheduleGrain (0, 0.6 + 0.3 * rng.uni(), 0.0, false); }
            }

            // ---- vortex ----
            if (vortexRateHz > 0.0 && vortexAmt > 0.001)
            {
                vortexAngle += sk::twoPi * vortexRateHz / sr;
                if (vortexAngle > sk::twoPi) vortexAngle -= sk::twoPi;
            }

            // ---- smoothed amounts ----
            const double k = 0.0025;
            const double mixS  = smMix.step (mixT, k);
            const double gainS = smGain.step (gainT, k);
            const double cloudS= smCloud.step (cloudT, k);
            const double rapS  = smRap.step (rapT, k);
            const double meldS = smMeld.step (meldT, k);
            const double rotS  = smRot.step (rotTarget, k);
            const double bloS  = smBloom.step (bloomT, k);
            const double taiS  = smTaint.step (taintT, k);
            const double halS  = smHallu.step (halluT, k);
            const double pacS  = smPac.step (pacT, k);
            const double cavS  = smCav.step (cavT, k);
            const double cavnS = smCavern.step (cavernT, k);

            // ---- pending grains ----
            for (int i = 0; i < nPend;)
            {
                if (--pend[(size_t) i].wait <= 0) { startGrain (pend[(size_t) i]); pend[(size_t) i] = pend[(size_t) (--nPend)]; }
                else ++i;
            }

            spatial.begin (bus);
            const int nv = bus.n;

            // ---- the spore cloud ----
            double cloudMono = 0.0;
            int nActive = 0;
            for (auto& g : grains)
            {
                if (! g.on) continue;
                ++nActive;
                if (g.d < 2.0) g.d = 2.0;
                double x = inRing.read (g.d);
                g.d += g.dd;
                const double ph = (double) g.age / (double) g.len;
                double env;
                if (g.shape == 0) env = sk::hann01 (ph);
                else if (g.shape == 1) { const double u = ph < 0.06 ? ph / 0.06 : (1.0 - ph) / 0.94; env = u * u; }
                else env = sk::hann01 (ph);
                x *= env * g.gain;
                g.lpS = g.lpC * g.lpS + (1.0 - g.lpC) * x;
                double y = g.lpS;
                if (rotK > 0.01) y = y * (1.0 - rotK * 0.6) + rotShape (y) * (rotK * 0.6);
                if (taintK > 0.01) y = foldShape (y, taintK);
                y *= cloudS;
                if (snap) g.pan = g.tgt;
                else if (moving) sk::approach (g.pan, g.tgt, 0.004, nv);
                bus.add (y, g.pan);
                cloudMono += y;
                if (++g.age >= g.len) g.on = false;
            }
            activeNow = nActive;
            lastCloud = cloudMono;

            // ---- the Sovereign: cap resonance on your own sound ----
            double bodyL = inL, bodyR = inR;
            {
                const double bl = capBp[0].process (inL), br = capBp[1].process (inR);
                bodyL = inL * (1.0 - capMix) + bl * capMix * 2.0;
                bodyR = inR * (1.0 - capMix) + br * capMix * 2.0;
                capPulseNow = (float) std::min (1.0, envCap.process (0.5 * (bl + br)) * 5.0 + stepPulse * (puffMode == 1 ? 0.5 : 0.0));
            }

            // ---- Pacify: a transient melter with inertia ----
            if (pacS > 0.003)
            {
                const double mono = 0.5 * (bodyL + bodyR);
                const double f = envPF.process (mono), s = envPS.process (mono);
                const double r = f / (s + 1.0e-4);
                const double tgt = 1.0 / (1.0 + pacS * 1.8 * std::max (0.0, r - 1.1));
                const double c = tgt < pacGain ? pacAtk : pacRel;
                pacGain = c * pacGain + (1.0 - c) * tgt;
                const double mk = 1.0 + 0.25 * pacS;
                bodyL *= pacGain * mk;
                bodyR *= pacGain * mk;
            }
            else { envPF.process (0.0); envPS.process (0.0); pacGain = 1.0; }

            // ---- Phantasm: stereo micro-detune ----
            double halL = bodyL, halR = bodyR;
            if (halS > 0.003)
            {
                phantasmPh += phantasmHz / sr;
                if (phantasmPh >= 1.0) phantasmPh -= 1.0;
                const double cents = halS * 38.0;
                halluShift[0].setCents (sk::sin01 (phantasmPh) * cents);
                halluShift[1].setCents (sk::sin01 (phantasmPh + 0.25) * cents);
                halluRing[0].push (bodyL);
                halluRing[1].push (bodyR);
                const double hl = halluShift[0].process (halluRing[0], 1.0);
                const double hr = halluShift[1].process (halluRing[1], 1.0);
                const double hm = halS * 0.72;
                halL = bodyL * (1.0 - hm) + hl * hm;
                halR = bodyR * (1.0 - hm) + hr * hm;
            }
            else { halluRing[0].push (bodyL); halluRing[1].push (bodyR); }

            // ---- the drone choir (Melding) ----
            double droneL = 0.0, droneR = 0.0;
            {
                const double gate = std::min (1.0, envMeld.process (monoIn) * 14.0);
                if (meldS > 0.004)
                {
                    meldF += (meldTarget - meldF) * 0.0006;
                    const double fL = meldF * 0.9976, fR = meldF * 1.0024;
                    meldPh[0] += fL / sr; meldPh[1] += fR / sr;
                    meldPh[2] += fL * 1.5 / sr; meldPh[3] += fR * 1.5 / sr;
                    meldPh[4] += fL * 2.0 / sr; meldPh[5] += fR * 2.0 / sr;
                    for (auto& p : meldPh) if (p >= 1.0) p -= 1.0;
                    auto voice = [&] (int i)
                    {
                        const double v = sk::sin01 (meldPh[(size_t) i]) + 0.35 * sk::sin01 (meldPh[(size_t) i] * 2.0)
                                       + 0.30 * sk::sin01 (meldPh[(size_t) (i + 2)]) + 0.18 * sk::sin01 (meldPh[(size_t) (i + 4)]);
                        return std::tanh (v * 0.9);
                    };
                    const double a = meldS * gate * 0.36;
                    const double cut = sk::lpCoef (sk::clampd (meldF * 5.0, 120.0, 900.0), sr);
                    meldLp[0] = cut * meldLp[0] + (1.0 - cut) * voice (0);
                    meldLp[1] = cut * meldLp[1] + (1.0 - cut) * voice (1);
                    droneL = meldLp[0] * a;
                    droneR = meldLp[1] * a;
                }
            }

            // ---- Rapport: the hyphae lattice ----
            double hy = 0.0;
            {
                const double rg = rapS * 0.7;
                const double bleed = bleedAmt * 0.45;
                const double rotLpC = nodeLpC;
                double outs[kNodes];
                for (int i = 0; i < kNodes; ++i)
                {
                    auto& ring = nodeRing[(size_t) i];
                    nodeD[(size_t) i] += (nodeDT[(size_t) i] - nodeD[(size_t) i]) * 0.0005;
                    double o = ring.read (nodeD[(size_t) i]);
                    nodeLp[(size_t) i] = rotLpC * nodeLp[(size_t) i] + (1.0 - rotLpC) * o;
                    o = nodeLp[(size_t) i];
                    nodeHp[(size_t) i] = nodeHpC * nodeHp[(size_t) i] + (1.0 - nodeHpC) * o;
                    o -= nodeHp[(size_t) i];
                    if (cavS > 0.01)
                    {
                        const double q = cavBp[(size_t) i].process (o);
                        o = o * (1.0 - cavS * 0.5) + q * cavS * 1.6;
                    }
                    nodeG[(size_t) i] += (nodeGT[(size_t) i] - nodeG[(size_t) i]) * 0.0008;
                    outs[i] = o;
                }
                for (int i = 0; i < kNodes; ++i)
                {
                    const int nx = (i + 1) & (kNodes - 1);
                    const double feed = (i & 1 ? halR : halL) * 0.5 + lastCloud * 0.45 + outs[i] * bleed;
                    nodeRing[(size_t) nx].push (sk::clampd (feed * nodeG[(size_t) nx], -3.0, 3.0));
                    const double send = outs[i] * rg * nodeG[(size_t) i];
                    if (moving) sk::approach (nodePan[(size_t) i], nodeTgt[(size_t) i], 0.004, nv);
                    bus.add (send, nodePan[(size_t) i]);
                    hy += send;
                    nodeAct[(size_t) i] = std::max (nodeAct[(size_t) i] * 0.9993f, (float) std::abs (outs[i] * nodeG[(size_t) i]));
                }
            }

            // ---- the wet sum, then Rot, Taint, Moss ----
            double wetL = halL + droneL + hy * 0.3;
            double wetR = halR + droneR + hy * 0.3;

            if (rotS > 0.003)
            {
                const double depth = rotS;
                rotClock += 1.0 / sr;
                const double wow = 0.0009 * sr * (0.6 * std::sin (sk::twoPi * 0.55 * rotClock) + 0.15 * std::sin (sk::twoPi * 6.1 * rotClock)
                                                  + 0.25 * std::sin (sk::twoPi * 0.17 * rotClock + 1.3));
                const double dl = depth * (0.004 * sr + wow);
                const double dr = depth * (0.004 * sr + 0.9 * wow);
                rotRing[0].push (wetL); rotRing[1].push (wetR);
                wetL = rotRing[0].read (std::max (1.0, dl));
                wetR = rotRing[1].read (std::max (1.0, dr));
                wetL = wetL * (1.0 - depth * 0.65) + rotShape (wetL) * (depth * 0.65);
                wetR = wetR * (1.0 - depth * 0.65) + rotShape (wetR) * (depth * 0.65);
                for (int c = 0; c < 2; ++c)
                {
                    double& w = c == 0 ? wetL : wetR;
                    rotLpS[(size_t) c] = rotLpC2 * rotLpS[(size_t) c] + (1.0 - rotLpC2) * w;
                    w = rotLpS[(size_t) c];
                    dcS[(size_t) c] = dcC * dcS[(size_t) c] + (1.0 - dcC) * w;
                    w -= dcS[(size_t) c];
                }
                // crumbling dropouts
                if (--dropNext <= 0)
                {
                    dropLeft = (int) (rng.range (0.004, 0.04 + 0.04 * depth) * sr);
                    dropNext = (int) (-std::log (std::max (1.0e-4, rng.uni())) / (0.25 + 4.0 * depth * depth) * sr);
                }
                if (dropLeft > 0) --dropLeft;
                dropG += ((dropLeft > 0 ? 0.28 : 1.0) - dropG) * 0.012;
                wetL *= dropG; wetR *= dropG;
            }
            else { rotRing[0].push (wetL); rotRing[1].push (wetR); dropG = 1.0; }

            if (taiS > 0.003)
            {
                stutRing[0].push (wetL); stutRing[1].push (wetR);
                wetL = foldShape (wetL, taiS);
                wetR = foldShape (wetR, taiS);
                const double rmF = sk::clampd (tracker.f0 > 0.0 ? tracker.f0 * 0.5 : 55.0, 28.0, 220.0);
                rmPh += rmF / sr; if (rmPh >= 1.0) rmPh -= 1.0;
                const double rm = sk::sin01 (rmPh);
                wetL = wetL * (1.0 - 0.4 * taiS) + wetL * rm * (0.55 * taiS);
                wetR = wetR * (1.0 - 0.4 * taiS) + wetR * rm * (0.55 * taiS);
                for (int c = 0; c < 2; ++c)
                {
                    double& w = c == 0 ? wetL : wetR;
                    taintLpS[(size_t) c] = taintLpC * taintLpS[(size_t) c] + (1.0 - taintLpC) * w;
                    w = taintLpS[(size_t) c];
                }
                // tape stumbles
                if (stumbleLeft <= 0 && --stumbleNext <= 0)
                {
                    if (rng.chance (0.45 + 0.5 * taiS))
                    {
                        stumbleSlice = std::max (256, (int) (rng.range (0.025, 0.085) * sr));
                        stumbleLeft = stumbleSlice * (2 + rng.below (3));
                        stumbleP = 0;
                        stumbleAt = stutRing[0].pos;
                    }
                    stumbleNext = (int) (-std::log (std::max (1.0e-4, rng.uni())) / (0.3 + 2.0 * taiS) * sr);
                }
                const double sbT = stumbleLeft > 0 ? 1.0 : 0.0;
                stumbleBlend += (sbT - stumbleBlend) * 0.02;
                if (stumbleLeft > 0 || stumbleBlend > 0.002)
                {
                    const int idx = (stumbleAt - stumbleSlice + stumbleP) & stutRing[0].mask;
                    const double sl = stutRing[0].buf[(size_t) idx], sr2 = stutRing[1].buf[(size_t) idx];
                    wetL = wetL * (1.0 - stumbleBlend) + sl * stumbleBlend;
                    wetR = wetR * (1.0 - stumbleBlend) + sr2 * stumbleBlend;
                    if (stumbleLeft > 0) { --stumbleLeft; if (++stumbleP >= stumbleSlice) stumbleP = 0; }
                }
            }
            else { stutRing[0].push (wetL); stutRing[1].push (wetR); stumbleLeft = 0; stumbleBlend = 0.0; }

            if (mossOn)
            {
                wetL = mossProcess (0, wetL);
                wetR = mossProcess (1, wetR);
            }

            // ---- Bioluminescence: octave-up shimmer, fed back ----
            double shimL = 0.0, shimR = 0.0;
            if (bloS > 0.003)
            {
                const double in = ((wetL + wetR) * 0.5 + (cloudMono + hy) * 0.5) * bloS * 0.55;
                shimRing.push (in + shimFb * 0.52);
                shimL = shimShift[0].process (shimRing, 1.0);
                shimR = shimShift[1].process (shimRing, 1.0);
                double m = 0.5 * (shimL + shimR);
                shimHpS = shimHpC * shimHpS + (1.0 - shimHpC) * m;
                m -= shimHpS;
                shimLpS = shimLpC * shimLpS + (1.0 - shimLpC) * m;
                shimFb = shimLpS;
                shimL *= 0.5; shimR *= 0.5;
            }
            else { shimRing.push (0.0); shimFb *= 0.99; }

            // ---- bus ----
            bus.add (wetL + shimL, sideL);
            bus.add (wetR + shimR, sideR);

            // ---- the cavern ----
            if (cavnS > 0.003)
            {
                double rev[8], rL, rR;
                reverb.processMulti ((wetL + wetR) * 0.22 + (cloudMono + hy) * 0.25 + (shimL + shimR) * 0.2, rev, rL, rR);
                const double rg = cavnS * 1.1;
                for (auto& r : rev) r *= rg;
                spatial.reverb (bus, rev, rL * 0.5 * rg, rR * 0.5 * rg);
            }

            // ---- render, dry/wet, limit ----
            bus.scaleAll (mixS * gainS * 0.85);
            bus.dryL = inL * (1.0 - mixS) * gainS;
            bus.dryR = inR * (1.0 - mixS) * gainS;
            spatial.render (bus, out);
            const int numOuts = spatial.outputs();
            limiter.process (out, numOuts);
            outLvl = std::max (outLvl * 0.9996, std::abs (out[0]) + std::abs (out[1]));
            inLvl = inEnv;
        }

        void fillView (View& vw) const
        {
            vw.level = (float) std::min (1.0, outLvl * 1.6);
            vw.inLevel = (float) std::min (1.0, inLvl * 3.0);
            vw.capPulse = capPulseNow;
            vw.meldEnergy = (float) (smMeld.v * std::min (1.0, envMeld.v * 14.0));
            vw.bloomGlow = (float) smBloom.v;
            vw.rotAmount = (float) smRot.v;
            vw.taint = (float) smTaint.v;
            vw.node = nodeAct;
            vw.step = step;
            vw.steps = std::max (4, (int) std::lround (params[pSteps]));
            int h = 0;
            for (int i = 0; i < vw.steps; ++i) if (params[(size_t) (pStep0 + i)] > 0.5f) ++h;
            vw.hits = h;
            vw.stepPulse = (float) stepPulse;
            vw.beatPhase = beatPhase;
            vw.playing = playing;
            vw.bpm = bpm;
            vw.ppq = curPq;
            vw.f0 = (float) tracker.f0;
            vw.voiced = tracker.voiced;
            vw.vortexAngle = (float) vortexAngle;
            vw.vortexAmount = (float) vortexAmt;
            vw.stumble = (float) stumbleBlend;
            vw.echoPulse = (float) echoPulse;
            vw.dropout = (float) (1.0 - dropG);
            vw.activeGrains = activeNow;
            vw.grainSerial = serial;
            vw.grains = events;
        }

    private:
        static constexpr int kCtl = 64;

        struct Spec
        {
            int wait = 0, len = 64, shape = 0, kind = 0;
            double d0 = 16.0, dd = 0.0, gain = 0.0, lpHz = 9000.0, az = 0.0, ratio = 1.0;
        };

        struct Grain
        {
            bool on = false;
            double d = 0.0, dd = 0.0, gain = 0.0, lpC = 0.0, lpS = 0.0, az = 0.0;
            int age = 0, len = 1, shape = 0;
            sk::Pan pan, tgt;
        };

        //----------------------------------------------------------------------
        inline double rotShape (double x) const
        {
            const double b = 0.12;
            return (sk::sat (x * rotDrive + b) - sk::sat (b)) * rotMakeup;
        }
        inline double foldShape (double x, double t) const
        {
            const double f = sk::sin01 (x * (0.16 + 0.9 * t));
            return x * (1.0 - 0.7 * t) + f * (0.7 * t * 1.1);
        }

        double mossProcess (int ch, double x)
        {
            auto& s = moss[(size_t) ch];
            switch (mossMode)
            {
                case 0: mossLp[(size_t) ch] = mossC * mossLp[(size_t) ch] + (1.0 - mossC) * x; return mossLp[(size_t) ch];
                case 1: return s[0].process (x);
                default: return s[1].process (s[0].process (x));
            }
        }

        // The orbit: static position blended with the orbiting one.
        void placeOrbit (sk::Pan& dst, double az, double stereoScale) const
        {
            sk::Pan a, b;
            spatial.placePan (a, az, 0.1, std::sin (az) * stereoScale);
            if (vortexAmt > 0.001)
            {
                const double az2 = sk::wrapPi (az + vortexAngle);
                spatial.placePan (b, az2, 0.1, std::sin (az2) * stereoScale);
                for (int i = 0; i < sk::MaxV; ++i) dst.g[i] = a.g[i] + (b.g[i] - a.g[i]) * vortexAmt;
            }
            else dst = a;
        }

        //----------------------------------------------------------------------
        // A puff: a handful of grains, plus the animating ghosts.
        void puff (double vel, double, bool manual)
        {
            const int n = 2 + (int) std::lround (sporesAmt * 12.0);
            const double spreadT = (0.02 + 0.10 * scatterAmt) * sr;
            for (int i = 0; i < n; ++i)
                scheduleGrain ((int) (rng.uni() * spreadT) + 1, vel * (0.55 + 0.45 * rng.uni()), 0.0, manual);
            if (resurrectAmt > 0.01 && ghostHold <= 0)
            {
                spawnGhosts();
                ghostHold = (int) (0.12 * sr);
            }
            sporeFlash = 1.0;
        }

        void scheduleGrain (int wait, double vel, double, bool manual)
        {
            if (nPend >= kPend) return;
            Spec s;
            s.wait = std::max (1, wait);
            const int caste = (int) std::lround (params[pSporeType]);
            const double jit = jitterAmt, scat = scatterAmt;
            double lenMul = 1.0, gain = 1.0;
            double st = 0.0;
            s.lpHz = 9000.0;
            bool rev = false;
            switch (caste)
            {
                case 0: lenMul = 1.0; s.lpHz = 11000.0; break;
                case 1: st = rng.chance (0.6) ? -12.0 : 0.0; lenMul = 1.7; s.lpHz = 2400.0; gain = 0.9; break;
                case 2:
                {
                    static const double c[] = { 0, 0, 0, 7, 12, -5 };
                    st = c[rng.below (6)] + rng.range (-1, 1) * (0.1 + 0.25 * (1.0 + jit));
                    lenMul = 0.85; s.lpHz = 9000.0; gain = 0.85;
                    break;
                }
                default:
                {
                    static const double c[] = { 0, 12, 7, -12, 12, 0 };
                    st = c[rng.below (6)];
                    rev = rng.chance (0.5);
                    lenMul = 0.6; s.shape = 1; s.lpHz = 12000.0;
                    break;
                }
            }
            st += -capPitchSt + rng.bip() * jit * 0.35;
            s.ratio = std::pow (2.0, st / 12.0);
            double len = sporeMs * 0.001 * sr * lenMul * (1.0 + rng.bip() * jit * 0.4);
            s.len = std::max (96, (int) len);
            s.gain = gain * vel * 0.5;
            s.az = (manual ? forcedAz + rng.bip() * 0.25 : rng.bip() * sk::pi * spreadAmt) * widthAmt;
            finishSpec (s, rev, 0.012 * sr + scat * 1.6 * sr * rng.uni());
            pend[(size_t) nPend++] = s;
        }

        // Start delay and read speed from the pitch ratio and direction.
        void finishSpec (Spec& s, bool reverse, double wantBack)
        {
            const double maxBack = 3.6 * sr;
            if (reverse)
            {
                s.dd = 1.0 + s.ratio;
                const double room = maxBack - s.len * s.dd;
                if (room < 32.0) { s.len = std::max (96, (int) ((maxBack - 32.0) / s.dd)); }
                s.d0 = sk::clampd (wantBack, 16.0, std::max (16.0, maxBack - s.len * s.dd));
            }
            else
            {
                s.dd = 1.0 - s.ratio;
                const double need = std::max (0.0, (s.ratio - 1.0) * s.len) + 16.0;
                s.d0 = sk::clampd (std::max (wantBack, need), need, maxBack - 16.0);
            }
        }

        void spawnGhosts()
        {
            static const double ratio[3] = { 1.0, 1.4983, 2.0 };
            static const double gains[3] = { 1.0, 0.62, 0.36 };
            static const double azs[3] = { 0.0, -0.9, 0.9 };
            const double want = resurrectQ * 60.0 / bpm * sr;
            for (int k = 0; k < 3 && nPend < kPend; ++k)
            {
                Spec s;
                s.wait = 1 + (int) (k * want);
                s.ratio = ratio[k] * std::pow (2.0, -capPitchSt / 12.0);
                s.len = std::max (256, (int) want);
                s.shape = 2; s.kind = 1;
                s.lpHz = 8000.0 - 1500.0 * k;
                s.gain = resurrectAmt * gains[k] * 0.85;
                s.az = azs[k] * widthAmt * sk::pi * 0.4;
                finishSpec (s, true, 16.0);
                pend[(size_t) nPend++] = s;
            }
            echoPulse = 1.0;
        }

        void startGrain (const Spec& s)
        {
            Grain* g = nullptr;
            for (int t = 0; t < kGrains; ++t)
            {
                nextGrain = (nextGrain + 1) % kGrains;
                if (! grains[(size_t) nextGrain].on) { g = &grains[(size_t) nextGrain]; break; }
            }
            if (g == nullptr) return;
            g->on = true;
            g->d = s.d0; g->dd = s.dd;
            g->len = std::max (64, s.len);
            g->age = 0; g->shape = s.shape;
            g->gain = s.gain;
            g->lpC = sk::lpCoef (s.lpHz, sr);
            g->lpS = 0.0;
            g->az = s.az;
            placeOrbit (g->pan, s.az, 1.0);
            g->tgt = g->pan;

            GrainEv& e = events[(size_t) (serial % kEvents)];
            e.az = (float) s.az; e.pitch = (float) s.ratio; e.amp = (float) std::min (1.0, s.gain * 2.0);
            e.size = (float) (s.len / sr); e.caste = (int) std::lround (params[pSporeType]); e.kind = s.kind;
            ++serial;
        }

        //----------------------------------------------------------------------
        void control()
        {
            const auto P = [this] (int i) { return (double) params[(size_t) i]; };

            sporesAmt  = P (pSpores) * 0.01;
            puffMode   = (int) std::lround (P (pPuffRate));
            capPitchSt = P (pCapSize);
            sporeMs    = P (pSporeSize);
            scatterAmt = P (pScatter) * 0.01;
            spreadAmt  = P (pColonySpread) * 0.01;
            jitterAmt  = P (pDecayFlutter) * 0.01;
            widthAmt   = P (pWidth) * 0.01;
            stepQ      = kSyncQuarters[(size_t) sk::clampd (std::round (P (pPuffSync)), 0.0, 5.0)];
            swingAmt   = P (pSwing) * 0.01;
            resurrectAmt = P (pResurrect) * 0.01;
            resurrectQ = kResurrectQuarters[(size_t) sk::clampd (std::round (P (pResurrectSync)), 0.0, 3.0)];
            bleedAmt   = P (pCrossBleed) * 0.01;
            vortexAmt  = P (pVortex) * 0.01;
            vortexRateHz = P (pVortexRate);
            phantasmHz = P (pPhantasmRate);
            rotK       = P (pRot) * 0.01;
            taintK     = P (pTaint) * 0.01;

            mixT = P (pMix) * 0.01;
            gainT = sk::dbToLin (P (pOutput));
            cloudT = P (pCloud) * 0.01;
            rapT = P (pRapport) * 0.01;
            meldT = P (pMelding) * 0.01;
            bloomT = P (pBloom) * 0.01;
            taintT = taintK;
            halluT = P (pHallucinate) * 0.01;
            pacT = P (pPacify) * 0.01;
            cavT = P (pCavity) * 0.01;
            cavernT = P (pCavern) * 0.01;
            rotTarget = rotK;

            // rates: swarm and drone
            swarmRate = (2.0 + 70.0 * sporesAmt * sporesAmt) * 2.0;
            droneRate = std::min (90.0, (1.5 + 7.0 * sporesAmt) / std::max (0.03, sporeMs * 0.001));

            // Pacify inertia
            const double sl = P (pSloth) * 0.01;
            pacAtk = sk::timeCoef (0.0006 + sl * 0.04, sr);
            pacRel = sk::timeCoef (0.03 + sl * 0.5, sr);

            // cap resonance
            capMix = 0.18;
            const double capHz = sk::clampd (420.0 * std::pow (2.0, -capPitchSt / 12.0), 90.0, 7500.0);
            for (auto& b : capBp) b.bandpass (sr, capHz, 2.6);

            // Rot tone
            rotDrive = 1.0 + 3.4 * rotK;
            rotMakeup = 1.0 / (0.55 + 0.45 * rotDrive);
            rotLpC2 = sk::lpCoef (sk::clampd (16000.0 - 12500.0 * rotK, 2500.0, 16000.0), sr);
            taintLpC = sk::lpCoef (sk::clampd (14000.0 - 8500.0 * taintK, 1800.0, 14000.0), sr);
            nodeLpC = sk::lpCoef (sk::clampd (9000.0 - 5500.0 * rotK, 1500.0, 12000.0), sr);
            nodeHpC = sk::lpCoef (35.0, sr);

            // Moss
            const double target = P (pMossCutoff);
            mossS += (target - mossS) * (snap ? 1.0 : 0.3);
            const int mode = (int) std::lround (P (pMeltTone));
            mossOn = mossS < 17400.0;
            if (mossOn && (std::abs (mossS - mossApplied) > mossApplied * 0.004 || mode != mossMode || snap))
            {
                mossMode = mode;
                mossApplied = mossS;
                mossC = sk::lpCoef (mossS, sr);
                for (auto& ch : moss)
                {
                    ch[0].lowpass (sr, mossS, mode == 2 ? 0.62 : 0.7071);
                    ch[1].lowpass (sr, mossS * (mode == 2 ? 0.92 : 1.0), mode == 2 ? 0.55 : 0.7071);
                }
            }

            // Melding follows the tracked pitch, folded to a sub-octave range
            if (tracker.f0 > 0.0)
            {
                double f = tracker.f0 * 0.5;
                while (f < 30.0) f *= 2.0;
                while (f > 140.0) f *= 0.5;
                meldTarget = f;
            }

            // cavity resonators, tuned to your pitch
            {
                static const double tune[] = { 1.0, 0.5, 1.5, 1.2 };
                static const double harm[kNodes] = { 1, 2, 3, 4, 5, 6, 8, 10 };
                const double base = sk::clampd ((tracker.f0 > 0.0 ? tracker.f0 : 110.0) * tune[(int) sk::clampd (std::round (P (pCavityTune)), 0.0, 3.0)], 55.0, 500.0);
                cavBase += (base - cavBase) * (snap ? 1.0 : 0.15);
                if (cavT > 0.005)
                    for (int i = 0; i < kNodes; ++i)
                        cavBp[(size_t) i].bandpass (sr, std::min (cavBase * harm[i], sr * 0.4), 9.0);
            }

            // Hyphae
            const int active = std::max (3, std::min (kNodes, (int) std::lround (P (pNetworkNodes))));
            const double cond = P (pHyphaeDelay) * 0.001 * sr;
            for (int i = 0; i < kNodes; ++i)
            {
                nodeDT[(size_t) i] = std::max (16.0, cond * nodeRatio[(size_t) i]);
                if (snap) nodeD[(size_t) i] = nodeDT[(size_t) i];
                nodeGT[(size_t) i] = i < active ? 1.0 : 0.0;
                if (snap) nodeG[(size_t) i] = nodeGT[(size_t) i];
            }

            // Reverb
            const double cs = P (pCavernSize) * 0.01;
            reverb.set (0.6 + 1.5 * cs, 0.7 + 7.0 * cs, 5200.0 - 1800.0 * cs, 1.0);
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));

            // Spatial positions: static or orbiting, blended by Vortex
            orbiting = vortexAmt > 0.001;
            if (orbiting != wasOrbiting) { spatialDirty = true; wasOrbiting = orbiting; }
            if (std::abs (widthAmt - lastWidth) > 1.0e-4 || active != lastActive) { spatialDirty = true; lastWidth = widthAmt; lastActive = active; }
            if (orbiting || snap || spatialDirty)
            {
                for (int i = 0; i < kNodes; ++i)
                {
                    const double base = ((double) i / (double) active) * sk::twoPi - sk::pi;
                    placeOrbit (nodeTgt[(size_t) i], sk::wrapPi (base), widthAmt);
                    if (snap) nodePan[(size_t) i] = nodeTgt[(size_t) i];
                }
                for (auto& g : grains)
                    if (g.on) placeOrbit (g.tgt, g.az, 1.0);
                moveTicks = 200;
                spatialDirty = false;
            }
            else if (moveTicks > 0) --moveTicks;
            moving = moveTicks > 0;
            spatial.placePan (sideL, -sk::pi * 0.4 * widthAmt, 0.05, -0.9 * widthAmt);
            spatial.placePan (sideR,  sk::pi * 0.4 * widthAmt, 0.05,  0.9 * widthAmt);

            if (snap)
            {
                smMix.v = mixT; smGain.v = gainT; smCloud.v = cloudT; smRap.v = rapT; smMeld.v = meldT;
                smRot.v = rotTarget; smBloom.v = bloomT; smTaint.v = taintT; smHallu.v = halluT;
                smPac.v = pacT; smCav.v = cavT; smCavern.v = cavernT;
                snap = false;
            }
            sporeFlash *= 0.9;
            echoPulse *= 0.96;
            if (ghostHold > 0) ghostHold -= kCtl;
        }

        //======================================================================
        double sr = 48000.0;
        int ctl = 0;
        bool snap = true, spatialDirty = true;
        std::array<float, kNumParams> params {};

        // transport
        double bpm = 120.0, ppq = 0.0, selfPpq = 0.0, curPq = 0.0;
        bool playing = false;
        long lastFired = -1000000000L;
        int step = 0;
        double stepPulse = 0.0, echoPulse = 0.0, sporeFlash = 0.0;
        float beatPhase = 0.0f;

        // buffers
        sk::Ring inRing, shimRing;
        std::array<sk::Ring, kNodes> nodeRing;
        std::array<sk::Ring, 2> halluRing, rotRing, stutRing;
        Tracker tracker;

        // grains
        std::array<Grain, kGrains> grains;
        std::array<Spec, kPend> pend;
        int nPend = 0, nextGrain = 0, activeNow = 0;
        std::array<GrainEv, kEvents> events {};
        int serial = 0;
        double forcedAz = 0.0;
        double swarmAcc = 0.0, droneAcc = 0.0, swarmRate = 10.0, droneRate = 10.0;
        int holdoff = 0, ghostHold = 0;

        // envelopes and filters
        sk::Env envFast, envSlow, envPF, envPS, envCap, envMeld, envOut, envInView;
        std::array<sk::Biquad, 2> capBp;
        std::array<std::array<sk::Biquad, 2>, 2> moss;
        std::array<double, 2> mossLp {};
        double mossS = 9000.0, mossApplied = 0.0, mossC = 0.5;
        int mossMode = 0;
        bool mossOn = false;

        // pacify
        double pacGain = 1.0, pacAtk = 0.9, pacRel = 0.999;

        // phantasm
        std::array<sk::Shifter, 2> halluShift;
        double phantasmPh = 0.0, phantasmHz = 0.8;

        // melding
        std::array<double, 6> meldPh {};
        std::array<double, 2> meldLp {};
        double meldF = 55.0, meldTarget = 55.0;

        // rapport
        std::array<double, kNodes> nodeRatio {}, nodeD {}, nodeDT {}, nodeG {}, nodeGT {}, nodeLp {}, nodeHp {};
        std::array<sk::Biquad, kNodes> cavBp;
        std::array<sk::Pan, kNodes> nodePan, nodeTgt;
        std::array<float, kNodes> nodeAct {};
        double cavBase = 110.0, nodeLpC = 0.5, nodeHpC = 0.99;
        double lastCloud = 0.0;

        // rot, taint, bloom
        double rotClock = 0.0;   // tape clock (seconds)
        double rotDrive = 1.0, rotMakeup = 1.0, rotLpC2 = 0.5, taintLpC = 0.5, dcC = 0.999;
        std::array<double, 2> rotLpS {}, taintLpS {}, dcS {};
        double dropG = 1.0;
        int dropLeft = 0, dropNext = 48000;
        int stumbleLeft = 0, stumbleSlice = 2000, stumbleP = 0, stumbleAt = 0, stumbleNext = 48000;
        double stumbleBlend = 0.0, rmPh = 0.0;
        std::array<sk::Shifter, 2> shimShift;
        double shimFb = 0.0, shimLpS = 0.0, shimHpS = 0.0, shimLpC = 0.5, shimHpC = 0.99;

        // vortex
        double vortexAngle = 0.0;
        bool orbiting = false, wasOrbiting = false, moving = false;
        int moveTicks = 0, lastActive = 6;
        double lastWidth = 0.75;

        // parameter cache
        double sporesAmt = 0.45, scatterAmt = 0.5, spreadAmt = 0.65, jitterAmt = 0.15, widthAmt = 0.75;
        double capPitchSt = 0.0, sporeMs = 160.0, capMix = 0.18;
        double stepQ = 0.25, swingAmt = 0.0, resurrectAmt = 0.0, resurrectQ = 0.5;
        double bleedAmt = 0.4, vortexAmt = 0.0, vortexRateHz = 0.35;
        double rotK = 0.0, taintK = 0.0;
        double mixT = 1.0, gainT = 1.0, cloudT = 0.7, rapT = 0.5, meldT = 0.35, bloomT = 0.4, taintT = 0.0, halluT = 0.2, pacT = 0.3, cavT = 0.25, cavernT = 0.3;
        double rotTarget = 0.0;
        int puffMode = 0;
        Sm smMix, smGain, smCloud, smRap, smMeld, smRot, smBloom, smTaint, smHallu, smPac, smCav, smCavern;

        double outLvl = 0.0, inLvl = 0.0;
        float capPulseNow = 0.0f;

        sk::Pan sideL, sideR;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Rng rng;
    };
}
