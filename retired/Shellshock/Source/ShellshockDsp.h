#pragma once

// Shellshock DSP (plain C++): what the world sounds like when the listener is hurt. It changes the sound it is given and adds
// sounds it makes itself (no samples): a ring in the ears, a heartbeat, breath, bubbles, a low thump and rumble.
//
//   State     - Severity 0..1 = the larger of the Stun dial and a blow. A blow (a TRIGGER, a loud hit on the track, or the song
//               starting) rises over Onset and wears off over Recover along a shape (Even, Lingering, Waves). Smoothed (~5 ms).
//   World     - the input delayed 10 ms (the room for a sway), then: a slow pitch sway (a modulated delay, a little different in
//               each ear), a smeared double (Drunk), a low-pass (two stages), a high-pass (Panic), and a duck of up to 24 dB.
//               A recipe per Effect sets how far each goes at full severity (Muffle, Duck, Sway are the dials).
//   Body      - not muffled or ducked: Ring (two close tones and a thin hiss that outlast the blow; Dying: a pure flatline tone
//               that arrives at the end), Heartbeat (lub-dub thumps at a rate set by the Effect), Breath (band-passed noise in
//               cycles), Bubbles (short rising blips), Pressure (a thump at each blow and a sub rumble while it lasts).
//   Transparent at severity 0 with nothing sounding: the output is the input delayed by the latency, exactly.
//   Latency   - 10 ms + the limiter's 1.5 ms, the same at every setting. Same seed, same sounds.
// No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "ShellshockParams.h"
#include "FailingDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace shk
{
    using sk::Biquad;

    class Dsp
    {
    public:
        struct View
        {
            float sev = 0, run = 0, ring = 0, beat = 0, breath = 0, lpHz = 20000.0f, duckDb = 0.0f;
            int triggers = 0, effect = 0;
            bool active = false;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate; mixPrimed = false;
            D = std::max (8, (int) std::lround (0.010 * sr));
            fail.prepare (sampleRate);
            failP.fill (0.0f); for (int i = 0; i < bro::kNumParams; ++i) failP[(size_t) i] = bro::kParams[i].def;
            fail.setParams (failP.data());
            limiter.prepare (sr);
            D = std::max (D, fail.getLatencySamples() - limiter.latency());   // pad the world path so a failing source and the world are equally late
            wL.init (D + (int) (0.12 * sr)); wR.init (D + (int) (0.12 * sr));
            hitEnv.set (sr, 0.0005, 0.06);
            limiter.prepare (sr);
            cOut = sk::timeCoef (0.010, sr);
            cBeatA = std::exp (-1.0 / (0.0025 * sr)); cBeatD = std::exp (-1.0 / (0.075 * sr)); cBeatD2 = std::exp (-1.0 / (0.09 * sr));
            cThumpA = std::exp (-1.0 / (0.004 * sr)); cThumpD = std::exp (-1.0 / (0.22 * sr));
            last.fill (-1.0e9f);
            dirty = true;
            reset();
        }

        void reset()
        {
            wL.clear(); wR.clear(); limiter.reset();
            for (auto& c : lp1) c.reset();
            for (auto& c : lp2) c.reset();
            for (auto& c : hp) c.reset();
            for (auto& c : brBp) c.reset();
            rng.seed (hash ((uint32_t) prm[pSeed] * 2654435761u + 11u));
            runActive = false; run = 0.0; runT = 0.0; runStart = 0.0; runLevel = 0.0; sev = 0.0; sevT = 0.0;
            ringEnv = 0.0; holdoff = 0; armed = true; tick = 0; outG = tOut;
            swPh = { rng.uni() * 6.28, rng.uni() * 6.28, rng.uni() * 6.28 };
            swD = 0.0; smearG = 0.0; duckG = 1.0; duckT = 1.0; lpOn = hpOn = false;
            beatLeft = 0.0; dubLeft = -1.0; rumbleLp = 0.0; breathPh = 0.0;
            for (auto& t : thump) t = Thump();
            for (auto& b : bubble) b = Bubble();
            ringPh = { 0.0, 0.0, 0.0 };
            bodyBeat = 0.0; bodyBreath = 0.0;
            triggers = 0;
        }

        int getLatencySamples() const { return std::max (D + limiter.latency(), fail.getLatencySamples()); }   // constant: the world path is padded up to the failing source's
        int maxLatencySamples() const { return getLatencySamples(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}

        void command (int c)
        {
            if (c == cmdTrigger) trigger (prm[pBlow] * 0.01);
            else if (c == cmdClear) { runActive = false; run = 0.0; ringEnv = 0.0; sevT = 0.0; sev = 0.0; }
        }

        void setTransport (double, double, bool playing)
        {
            if (playing && ! wasPlaying && (int) std::lround (prm[pTrigger]) == 2) trigger (prm[pBlow] * 0.01);
            wasPlaying = playing;
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            if (v[pSeed] != prm[pSeed]) rng.seed (hash ((uint32_t) v[pSeed] * 2654435761u + 11u));
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            mix = v[pMix] * 0.01; if (! mixPrimed) { mixS = mix; mixPrimed = true; }
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            const int eff = clampi ((int) std::lround (v[pEffect]), 0, 6);
            failing = eff >= 5; failMachine = eff == 6;
            effect = std::min (eff, 4);   // the world's own recipes: a failing source uses Concussion's while the world path is off
            const double bf[5] = { 650.0, 420.0, 600.0, 1150.0, 520.0 };
            for (auto& c : brBp) c.bandpass (sr, bf[effect], 0.8);
            if (failing)
            {   // Dwindling's engine: health follows the severity; the rest are its defaults, Muffle is its dullness, Seed its seed
                float b[bro::kNumParams];
                for (int i = 0; i < bro::kNumParams; ++i) b[i] = bro::kParams[i].def;
                b[bro::pMode] = failMachine ? 1.0f : 0.0f; b[bro::pHealth] = 100.0f; b[bro::pCourse] = 0.0f; b[bro::pDull] = v[pMuffle]; b[bro::pSeed] = v[pSeed];
                b[bro::pMix] = 100.0f; b[bro::pOutput] = 0.0f; b[bro::pCeiling] = v[pCeiling]; b[bro::pFlat] = 1.0f;
                for (int i = 0; i < bro::kNumParams; ++i) failP[(size_t) i] = b[i];
                fail.setParams (failP.data());
            }
            tick = 0;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // a loud hit starts a blow
            const double pk = std::max (std::abs (inL), std::abs (inR));
            const double he = hitEnv.process (pk);
            if (holdoff > 0) --holdoff;
            if ((int) std::lround (prm[pTrigger]) == 1)
            {
                const double th = sk::dbToLin (prm[pThresh]);
                if (armed && holdoff <= 0 && he > th)
                {
                    const double over = sk::clampd ((20.0 * std::log10 (std::max (he, 1.0e-9)) - (double) prm[pThresh]) / 12.0, 0.0, 1.0);
                    trigger (prm[pBlow] * 0.01 * (0.6 + 0.4 * over));
                    armed = false; holdoff = (int) (0.4 * sr);
                }
                else if (! armed && holdoff <= 0 && he < th * 0.5) armed = true;
            }

            if (--tick <= 0) { tick = kTick; control(); }

            wL.push (inL); wR.push (inR);
            if (failing)
            {
                // the source fails: health = 1 - severity (Dwindling's engine), dry is the input as late as the engine makes it
                failP[(size_t) bro::pHealth] = (float) (100.0 * (1.0 - std::clamp (sev, 0.0, 1.0)));
                if ((fTick++ & 63) == 0) fail.setParams (failP.data());
                double fo[8] = {};
                fail.process (inL, inR, fo);
                const int lat = fail.getLatencySamples();
                const double dL = wL.readInt (lat), dR = wR.readInt (lat);
                mixS += (mix - mixS) * 0.0033;
                outG += (tOut - outG) * (1.0 - cOut);
                const double fl = ((1.0 - mixS) * dL + mixS * fo[0]) * outG, fr = ((1.0 - mixS) * dR + mixS * fo[1]) * outG;
                out[0] = std::isfinite (fl) ? fl : 0.0; out[1] = std::isfinite (fr) ? fr : 0.0;
                for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
                return;
            }
            const double dryL = wL.readInt (D), dryR = wR.readInt (D);

            // the world: sway, a smeared double, tone, duck
            swPh[0] += swInc[0]; swPh[1] += swInc[1]; swPh[2] += swInc[2];
            if (swPh[0] > 6.283185307) swPh[0] -= 6.283185307;
            if (swPh[1] > 6.283185307) swPh[1] -= 6.283185307;
            if (swPh[2] > 6.283185307) swPh[2] -= 6.283185307;
            double xl, xr;
            if (swD > 0.01)
            {
                const double mL = 0.7 * std::sin (swPh[0]) + 0.3 * std::sin (swPh[1]);
                const double mR = 0.7 * std::sin (swPh[0] + 0.9) + 0.3 * std::sin (swPh[1] + 1.7);
                xl = wL.read ((double) D + swD * mL); xr = wR.read ((double) D + swD * mR);
            }
            else { xl = dryL; xr = dryR; }
            if (smearG > 0.001)
            {
                const double dS = (double) D + 0.040 * sr + 0.012 * sr * std::sin (swPh[2]);
                xl += smearG * wL.read (dS); xr += smearG * wR.read (dS + 0.007 * sr);
            }
            if (lpOn) { xl = lp2[0].process (lp1[0].process (xl)); xr = lp2[1].process (lp1[1].process (xr)); }
            if (hpOn) { xl = hp[0].process (xl); xr = hp[1].process (xr); }
            duckG += (duckT - duckG) * 0.002;
            xl *= duckG; xr *= duckG;

            // the body: made up, not muffled or ducked
            double bl = 0.0, br = 0.0;
            if (bodyOn) body (bl, br);

            const double wl = xl + bl, wr = xr + br;
            mixS += (mix - mixS) * 0.0033;   // Mix glides to a new setting (about 7 ms)
            const double zl = (1.0 - mixS) * dryL + mixS * wl, zr = (1.0 - mixS) * dryR + mixS * wr;
            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { zl * outG, zr * outG };
            limiter.process (io, 2);
            out[0] = std::isfinite (io[0]) ? io[0] : 0.0; out[1] = std::isfinite (io[1]) ? io[1] : 0.0;
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
        }

        void fillView (View& vw) const
        {
            vw.sev = (float) sev; vw.run = (float) run; vw.ring = (float) ringEnv; vw.beat = (float) bodyBeat; vw.breath = (float) bodyBreath;
            vw.lpHz = (float) lpHzNow; vw.duckDb = (float) (20.0 * std::log10 (std::max (duckT, 1.0e-4)));
            vw.triggers = triggers; vw.effect = effect; vw.active = runActive || sev > 0.002;
        }

        // the shape of a recovery: 1 at the start, 0 at the end
        static double shape (int s, double u)
        {
            u = std::clamp (u, 0.0, 1.0);
            switch (s)
            {
                case 1:  return 1.0 - u * u * u;
                case 2:  return std::pow (1.0 - u, 1.2) * (0.65 + 0.35 * std::cos (6.283185307 * 3.0 * u));
                default: return std::pow (1.0 - u, 1.6);
            }
        }
        // a blow's whole run at u of Recover (after the onset): used by the editor's picture
        static double recipeLp (int e, double m, double s)
        {
            const double fl[5] = { 500.0, 450.0, 3500.0, 3200.0, 350.0 }, cv[5] = { 0.8, 0.6, 1.0, 0.7, 0.7 };
            return 21000.0 * std::pow (fl[e] / 21000.0, m * std::pow (s, cv[e]));
        }

    private:
        static constexpr int kTick = 32;
        static int clampi (int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }
        static uint32_t hash (uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
        static double smoothstep (double a, double b, double x) { const double t = std::clamp ((x - a) / (b - a), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }

        void trigger (double level)
        {
            level = std::clamp (level, 0.0, 1.0);
            if (level <= 0.0) return;
            runStart = run; runLevel = std::max (level, run); runT = 0.0; runActive = true; ++triggers;
            // a low thump at the blow
            const double pr = prm[pPressure] * 0.01;
            if (pr > 0.0)
            {
                auto& t = thump[(size_t) thumpIdx]; thumpIdx = (thumpIdx + 1) % 2;
                t.on = true; t.a = 1.0; t.b = 1.0; t.ph = 0.0; t.f = 46.0; t.amp = pr * level * 0.8;
            }
        }

        static void copyCoef (Biquad& d, const Biquad& s) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }

        //======================================================================
        // the control tick: the state, then the recipe of the Effect at that state
        void control()
        {
            const double dt = (double) kTick / sr;
            if (runActive)
            {
                runT += dt;
                const double on = std::max (0.005, (double) prm[pOnset] * 0.001), rec = std::max (0.5, (double) prm[pRecover]);
                if (runT < on) { const double u = runT / on, k = u * u * (3.0 - 2.0 * u); run = runStart + (runLevel - runStart) * k; }
                else
                {
                    const double u = (runT - on) / rec;
                    if (u >= 1.0) { run = 0.0; runActive = false; }
                    else run = runLevel * shape ((int) std::lround (prm[pShape]), u);
                }
            }
            sevT = std::max (prm[pStun] * 0.01, run);
            sev += (sevT - sev) * 0.2;
            if (sev < 1.0e-4 && sevT <= 0.0) sev = 0.0;
            const double s = sev;

            const double m = prm[pMuffle] * 0.01, dk = prm[pDuck] * 0.01, sw = prm[pSway] * 0.01, pr = prm[pPressure] * 0.01;
            const double ringL = prm[pRing] * 0.01, heartL = prm[pHeart] * 0.01, breathL = prm[pBreath] * 0.01, bubL = prm[pBubbles] * 0.01;
            const double tp = 6.283185307179586;

            // ---- the recipe of the Effect
            double lpK = 0.0, hpHz = 0.0, duckDb = 0.0, depth = 0.0, r1 = 0.4, r2 = 0.9, smear = 0.0;
            double bpm = 70.0, heartA = 0.0, breathPeriod = 3.0, breathA = 0.0, rumbleA = 0.0, bubRate = 0.0;
            double ringTarget = 0.0;
            switch (effect)
            {
                case 0:   // concussion
                    lpK = m * std::pow (s, 0.8);
                    duckDb = -24.0 * dk * std::pow (s, 0.9);
                    depth = 0.0015 * sr * sw * s; r1 = 0.33; r2 = 0.8;
                    bpm = 68.0 + 40.0 * s; heartA = heartL * std::pow (s, 0.7);
                    breathPeriod = 3.0; breathA = breathL * s;
                    rumbleA = pr * s * 0.15;
                    ringTarget = ringL * std::pow (s, 0.6);
                    break;
                case 1:   // underwater
                    lpK = m * std::pow (s, 0.6);
                    duckDb = -14.0 * dk * s;
                    depth = 0.006 * sr * sw * s; r1 = 0.7; r2 = 0.37;
                    bpm = 58.0; heartA = heartL * s * 0.8;
                    breathPeriod = 4.5; breathA = breathL * s * 0.8;
                    rumbleA = pr * s * 0.5; bubRate = bubL * s * 7.0;
                    ringTarget = ringL * 0.4 * s;
                    break;
                case 2:   // drunk
                    lpK = m * s;
                    duckDb = -10.0 * dk * s;
                    depth = 0.008 * sr * sw * s; r1 = 0.45; r2 = 1.1;
                    smear = 0.32 * s * sw;
                    bpm = 64.0 + 12.0 * s; heartA = heartL * s * 0.8;
                    breathPeriod = 3.5; breathA = breathL * s;
                    rumbleA = pr * s * 0.1;
                    ringTarget = ringL * 0.5 * s;
                    break;
                case 3:   // panic
                    lpK = m * std::pow (s, 0.7);
                    hpHz = 30.0 + 280.0 * m * s;
                    duckDb = -10.0 * dk * s;
                    depth = 0.0008 * sr * sw * s; r1 = 1.3; r2 = 2.1;
                    bpm = 95.0 + 75.0 * s; heartA = heartL * std::pow (s, 0.6);
                    breathPeriod = 2.2 - 1.2 * s; breathA = breathL * s;
                    rumbleA = pr * s * 0.25;
                    ringTarget = ringL * 0.35 * s;
                    break;
                default:  // dying
                    lpK = m * std::pow (s, 0.7);
                    duckDb = -24.0 * dk * std::pow (s, 0.8);
                    depth = 0.003 * sr * sw * s; r1 = 0.2; r2 = 0.13;
                    bpm = 70.0 - 45.0 * s; heartA = heartL * std::pow (s, 0.5) * (1.0 - smoothstep (0.93, 1.0, s));
                    breathPeriod = 2.5 + 3.5 * s; breathA = breathL * s * (1.0 - smoothstep (0.93, 1.0, s));
                    rumbleA = pr * s * 0.1;
                    ringTarget = ringL * smoothstep (0.88, 1.0, s);   // the flatline
                    break;
            }

            // tone: two low-pass stages, bypassed at (nearly) nothing
            if (lpK > 0.01)
            {
                lpHzNow = std::min (recipeLp (effect, m, s), 0.45 * sr);
                Biquad a, b; a.lowpass (sr, lpHzNow, 0.62); b.lowpass (sr, lpHzNow, 0.9);
                for (int c = 0; c < 2; ++c) { copyCoef (lp1[(size_t) c], a); copyCoef (lp2[(size_t) c], b); }
                lpOn = true;
            }
            else { if (lpOn) { for (auto& c : lp1) c.reset(); for (auto& c : lp2) c.reset(); } lpOn = false; lpHzNow = 21000.0; }
            if (hpHz > 35.0)
            {
                Biquad a; a.highpass (sr, hpHz, 0.7);
                for (int c = 0; c < 2; ++c) copyCoef (hp[(size_t) c], a);
                hpOn = true;
            }
            else { if (hpOn) for (auto& c : hp) c.reset(); hpOn = false; }

            duckT = sk::dbToLin (duckDb);
            swT = std::min (depth, (double) (D - 4));
            swD += (swT - swD) * 0.2;
            swInc = { tp * r1 / sr, tp * r2 / sr, tp * 0.31 / sr };
            smearG += (smear - smearG) * 0.2;

            // ---- the body
            // the ring lingers: it follows the severity up at once and down slowly (Dying: the flatline follows it)
            const double ringSrc = ringTarget;
            if (ringSrc > ringEnv) ringEnv += (ringSrc - ringEnv) * 0.3;
            else if (effect == 4) ringEnv += (ringSrc - ringEnv) * 0.2;
            else ringEnv *= std::exp (-dt / (0.4 * std::max (1.0, (double) prm[pRecover])));
            if (ringEnv < 1.0e-4 && ringSrc <= 0.0) ringEnv = 0.0;
            ringHz = prm[pRingHz];

            hbBpm = std::max (20.0, bpm); hbAmp += (heartA - hbAmp) * 0.2;
            brPeriod = std::max (0.6, breathPeriod); brAmp += (breathA - brAmp) * 0.2;
            rumbleG += (rumbleA - rumbleG) * 0.2;
            bubRateNow = bubRate;
            pressure = pr;
            bodyOn = ringEnv > 1.0e-4 || hbAmp > 1.0e-4 || brAmp > 1.0e-4 || rumbleG > 1.0e-4 || bubRate > 0.0 || anyVoice();
        }

        bool anyVoice() const
        {
            for (auto& t : thump) if (t.on) return true;
            for (auto& b : bubble) if (b.on) return true;
            return bodyBeat > 1.0e-4 || beatE1 > 1.0e-4 || beatE2 > 1.0e-4;
        }

        //======================================================================
        struct Thump { bool on = false; double a = 1, b = 1, ph = 0, f = 46, amp = 0; };
        struct Bubble { bool on = false; double ph = 0, f = 400, k = 0, env = 0, dec = 0.999, pan = 0.5, amp = 0, age = 0; };

        inline void body (double& bl, double& br)
        {
            constexpr double tp = 6.283185307179586;

            // ring: two close tones and a thin hiss; the flatline (Dying) is one pure tone
            if (ringEnv > 1.0e-5)
            {
                ringT += 1.0 / sr;
                const double f = ringHz;
                ringPh[0] += tp * f / sr; ringPh[1] += tp * f * 1.0046 / sr;
                if (ringPh[0] > tp) ringPh[0] -= tp;
                if (ringPh[1] > tp) ringPh[1] -= tp;
                double l, r;
                if (effect == 4) { l = r = std::sin (ringPh[0]) * 0.09; }
                else
                {
                    const double trem = 1.0 + 0.1 * std::sin (tp * 0.37 * ringT) + 0.05 * std::sin (tp * 1.1 * ringT);
                    const double hiss = rng.bip();
                    hissL += 0.15 * (hiss - hissL);   // the hiss with its lows taken away
                    const double thin = hiss - hissL;
                    l = trem * (0.6 * std::sin (ringPh[0]) + 0.35 * std::sin (ringPh[1])) * 0.10 + thin * 0.016;
                    r = trem * (0.6 * std::sin (ringPh[0] + 0.7) + 0.35 * std::sin (ringPh[1] + 0.3)) * 0.085 + thin * 0.016;
                }
                bl += l * ringEnv; br += r * ringEnv;
            }

            // heartbeat: lub, then dub
            if (hbAmp > 1.0e-4 || beatE1 > 1.0e-4 || beatE2 > 1.0e-4)
            {
                if (hbAmp > 1.0e-4)
                {
                    if (--beatLeft <= 0.0)
                    {
                        const double period = 60.0 / hbBpm * sr;
                        const double jit = effect == 4 ? (rng.uni() - 0.35) * 0.5 : (rng.uni() - 0.5) * 0.04;
                        beatLeft = period * (1.0 + jit);
                        beatAmp1 = effect == 4 ? 0.45 + 0.55 * rng.uni() : 1.0;
                        beatE1 = 1.0; beatA1 = 1.0; beatPh1 = 0.0;
                        dubLeft = period * 0.28;
                    }
                    if (dubLeft >= 0.0 && --dubLeft < 0.0)
                    {
                        beatE2 = 0.7; beatA2 = 1.0; beatPh2 = 0.0; dubLeft = -1.0;
                    }
                }
                double h = 0.0;
                if (beatE1 > 1.0e-4)
                {
                    beatA1 *= cBeatA; beatE1 *= cBeatD;
                    const double env = beatE1 * (1.0 - beatA1);
                    beatPh1 += tp * (44.0 + 18.0 * beatE1) / sr; if (beatPh1 > tp) beatPh1 -= tp;
                    h += std::sin (beatPh1) * env * beatAmp1;
                }
                if (beatE2 > 1.0e-4)
                {
                    beatA2 *= cBeatA; beatE2 *= cBeatD2;
                    const double env = beatE2 * (1.0 - beatA2);
                    beatPh2 += tp * (38.0 + 14.0 * beatE2) / sr; if (beatPh2 > tp) beatPh2 -= tp;
                    h += std::sin (beatPh2) * env * beatAmp1;
                }
                bodyBeat = std::max (bodyBeat * 0.9995, std::min (1.0, std::abs (h) * 1.2));
                const double g = hbAmp * 0.4;
                bl += h * g; br += h * g;
            }
            else bodyBeat *= 0.999;

            // breath: band-passed noise in cycles
            if (brAmp > 1.0e-4)
            {
                breathPh += 1.0 / (brPeriod * sr);
                if (breathPh >= 1.0) { breathPh -= 1.0; breathJit = 0.8 + 0.4 * rng.uni(); }
                const double e = std::pow (std::sin (3.14159265 * breathPh), 2.0) * breathJit;
                const double n = brBp[0].process (rng.bip());
                const double x = n * e * brAmp * 0.55;
                bodyBreath = e;
                bl += x * 0.9; br += x * 0.9;
            }
            else bodyBreath *= 0.99;

            // rumble
            if (rumbleG > 1.0e-4)
            {
                rumbleLp += 0.012 * (rng.bip() - rumbleLp);
                const double x = rumbleLp * rumbleG * 5.0;
                bl += x; br += x;
            }

            // thumps at a blow
            for (auto& t : thump)
                if (t.on)
                {
                    t.a *= cThumpA; t.b *= cThumpD;
                    t.f = 28.0 + 18.0 * t.b;
                    t.ph += tp * t.f / sr; if (t.ph > tp) t.ph -= tp;
                    const double x = std::sin (t.ph) * t.b * (1.0 - t.a) * t.amp;
                    bl += x; br += x;
                    if (t.b < 1.0e-3) t.on = false;
                }

            // bubbles
            if (bubRateNow > 0.0 && rng.uni() < bubRateNow / sr)
                for (auto& b : bubble)
                    if (! b.on)
                    {
                        b.on = true; b.ph = 0.0; b.age = 0.0; b.f = rng.range (250.0, 1100.0);
                        const double dur = rng.range (0.04, 0.11);
                        b.k = std::pow (2.4, 1.0 / (dur * sr)); b.dec = std::exp (-1.0 / (dur * 0.55 * sr));
                        b.env = 1.0; b.pan = rng.uni(); b.amp = rng.range (0.4, 1.0) * prm[pBubbles] * 0.01 * 0.18;
                        break;
                    }
            for (auto& b : bubble)
                if (b.on)
                {
                    b.f = std::min (b.f * b.k, 4000.0); b.env *= b.dec;
                    b.ph += tp * b.f / sr; if (b.ph > tp) b.ph -= tp;
                    const double x = std::sin (b.ph) * b.env * b.amp * (1.0 - std::exp (-(b.age += 1.0) / (0.002 * sr)));
                    bl += x * (1.0 - 0.7 * b.pan); br += x * (0.3 + 0.7 * b.pan);
                    if (b.env < 2.0e-3) b.on = false;
                }
        }

        //======================================================================
        double sr = 48000.0;
        int D = 480;
        bro::Dsp fail; std::array<float, bro::kNumParams> failP {}; bool failing = false, failMachine = false; int fTick = 0;
        float prm[kNumParams] = {};
        std::array<float, kNumParams> last {};
        bool dirty = true, wasPlaying = false;
        sk::Rng rng;
        sk::Ring wL, wR;
        sk::Env hitEnv;
        sk::Limiter limiter;
        std::array<Biquad, 2> lp1, lp2, hp, brBp;   // (brBp: [0] used, [1] spare)
        int effect = 0;
        double mixS = 1.0; bool mixPrimed = false;
        double mix = 1.0, tOut = 1.0, outG = 1.0, cOut = 0.99;

        // state
        bool runActive = false, armed = true;
        double run = 0.0, runT = 0.0, runStart = 0.0, runLevel = 0.0, sev = 0.0, sevT = 0.0;
        int holdoff = 0, tick = 0, triggers = 0, thumpIdx = 0;

        // world
        std::array<double, 3> swPh {}, swInc {};
        double swD = 0.0, swT = 0.0, smearG = 0.0, duckG = 1.0, duckT = 1.0, lpHzNow = 21000.0;
        bool lpOn = false, hpOn = false;

        // body
        bool bodyOn = false;
        double ringEnv = 0.0, ringT = 0.0, ringHz = 5200.0, hissL = 0.0;
        std::array<double, 3> ringPh {};
        double hbBpm = 70.0, hbAmp = 0.0, beatLeft = 0.0, dubLeft = -1.0, beatAmp1 = 1.0;
        double beatE1 = 0.0, beatA1 = 1.0, beatPh1 = 0.0, beatE2 = 0.0, beatA2 = 1.0, beatPh2 = 0.0;
        double cBeatA = 0.0, cBeatD = 0.0, cBeatD2 = 0.0, cThumpA = 0.0, cThumpD = 0.0;
        double bodyBeat = 0.0, bodyBreath = 0.0;
        double brPeriod = 3.0, brAmp = 0.0, breathPh = 0.0, breathJit = 1.0;
        double rumbleG = 0.0, rumbleLp = 0.0, bubRateNow = 0.0, pressure = 0.0;
        std::array<Thump, 2> thump {};
        std::array<Bubble, 6> bubble {};

    };
}
