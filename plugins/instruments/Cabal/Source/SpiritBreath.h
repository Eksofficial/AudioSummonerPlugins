#pragma once

// Cabal, Breath: a reed, a pair of lips or an air jet on a pipe. Everything runs at twice the rate under 50 kHz.
//  - Reed: the reed sits between two lengths of pipe, both open at the far end. Together they are one period long, so the pitch does
//    not depend on where it sits: in the middle only odd partials sound (a cylinder, a clarinet), near one end all of them (a cone,
//    a saxophone). The reed is a spring that the pressure closes; the flow through it follows the root of the pressure drop.
//  - Lips: a spring that the pressure blows open, on a pipe that sends back every partial. The idea is Forged's Brass, solved anew.
//  - Flute: the wave at the mouth bends the jet, the jet takes time to cross to the edge, there it blows in or out (tanh).
// The pipe's length is the period less the delay of every filter; phys::Ear takes out what the reed, lips or jet pull. Plain C++, no JUCE.

#include "SpiritIron.h"

namespace cnc
{
    struct SpiritBreath final : Spirit
    {
        enum { kReed, kLip, kFlute };

        void prepare (double rate, int) override
        {
            sr = phys::clampv (rate, 8000.0, 768000.0); over = sr < 50000.0 ? 2 : 1; R = sr * over;
            const int P = phys::pow2 (R / kLow + 16), J = P / 2, W = phys::pow2 (sr / kLow + 16);
            mem.assign ((size_t) (P + J + W + 2 * kSteep), 0.0f);
            bore.set (mem.data(), P); side.set (mem.data() + P, J); body.set (mem.data() + P + J, W);
            for (int i = 0; i < 2; ++i) steep[i].set (mem.data() + P + J + W + i * kSteep, kSteep);
            hush.prepare (sr); start ({}, nullptr, 1);
        }
        void start (const NoteInfo& n, const LayerData*, std::uint32_t seed) override
        {
            std::fill (mem.begin(), mem.end(), 0.0f); bore.w = side.w = body.w = 0; for (auto& s : steep) s.w = 0;
            half.clear(); half2.clear(); ear.reset(); ease.reset(); hush.reset(); mute = {};
            rng.seed (seed * 2654435761u + 211u); nz.seed (seed * 1664525u + 313u); nz.setRate (R);
            vel = phys::clampv (n.velocity, 0.0f, 1.0f); on = vel > 0.0f; legato = n.legato; released = choked = false; first = true; kind = -1;
            c = {}; d = {}; std::fill_n (hist, 2048, 0.0f); hw = 0; away = flow = 0; fresh = true; retongue = false; lastMute = -1; press = 0; age = 0; hold = 0; h = 1; hv = 0; bellLp = holeLp = sideLp = dcX = dcY = apX = 0; nzLp = nzLp2 = 0; growlPh = rng.next(); growlHz = rng.range (24.0, 31.0); vibPh = rng.next() * 0.2; chiff = 0; click = 0; kick = 0;
            jetLp = jetEnv = wake = wakeAmp = 0; wakePh = 1; oX = oY = 0; outPk = 0; bodyLp = 0; xg = 1; opening = 0;
        }
        void release() override { released = true; }
        void choke() override { choked = true; }
        unsigned accepts() const override { return acStrike | acExcite | acFM | acBody; }
        bool silent() const override { return hush.silent(); }

        void render (SpiritBlock& given) override
        {
            using phys::clampv;
            SpiritBlock b = given; const int now = clampv ((int) (b.opt[0] + 0.5f), 0, 2); if (now != kind) ease.reset();
            ease.run (b.dial, eBreath, now, 0xfffu, sr); control (b);
            if (b.strikeAt >= 0 && b.strikeVel > 0.0f) { vel = clampv (b.strikeVel, 0.0f, 1.0f); choked = false; tongue (vel, b.strikeAt); }     // the tongue stops the air, then lets go
            if (first) { if (on) attack(); first = false; }
            if (hush.silent() && b.excite == nullptr && (released || choked || ! on))
            {
                std::fill_n (b.outL, kBlock, 0.0f); std::fill_n (b.outR, kBlock, 0.0f); outPk = 0; return;
            }
            const int N = kBlock * over; const double inv = 1.0 / N; Set s; const double* from = &c.P; const double* to = &d.P; double* step = &s.P;
            bool glides = false; for (int i = 0; i < Set::kN; ++i) { step[i] = (to[i] - from[i]) * inv; glides = glides || step[i] != 0; }
            const bool blow = on && ! released && ! choked, bent = b.fm != nullptr;
            const double upA = 1.0 - std::exp (-1.0 / (rise * R)), dnA = 1.0 - std::exp (-1.0 / ((choked ? 0.004 : 0.02) * R)), nA = 1.0 - std::exp (-phys::kTau * 6000.0 / R), nB = 1.0 - std::exp (-phys::kTau * 700.0 / R);
            const double hz0 = b.pitchHz != nullptr ? 0.0 : 261.63, ratio = ear.ratio() * d.Pfix;
            const double chA = std::exp (-1.0 / ((kind == kFlute ? 0.055 : 0.035) * R)), kA = std::exp (-1.0 / (0.0025 * R));
            dcR = std::exp (-phys::kTau * std::min (12.0, 0.04 * note) / R);
            float hearing[kBlock]; float pk = 0; const double tubeStep = (tubeRatio - tubeNow) / kBlock;
            for (int i = 0; i < kBlock; ++i)
            {
                double hz = b.pitchHz != nullptr ? (double) b.pitchHz[i] : hz0; tubeNow += tubeStep; hz = clampv (hz, 1.0, 30000.0) * tubeNow;
                double P0 = R / clampv (hz, kLow, R * 0.12) * ratio; if (bent) P0 /= 1.0 + 0.15 * clampv (b.fm[i], -2.0f, 2.0f);
                const double drive = b.excite != nullptr ? clampv (b.excite[i], -4.0f, 4.0f) * 0.35 : 0.0;
                double o[2] = {}, w[2] = {};
                for (int q = 0; q < over; ++q)
                {
                    if (glides) { double* x = &c.P; for (int k = 0; k < Set::kN; ++k) x[k] += step[k]; }
                    // the breath
                    if (hold > 0) --hold;
                    const double aim = blow && hold == 0 ? 1.0 : 0.0; press += (aim - press) * (aim > press ? upA : dnA); if (press < 1.0e-7) press = 0;
                    const double t = age / R; age += 1.0;
                    vibPh += vibHz / R; growlPh += growlHz / R; if (vibPh >= 1) vibPh -= 1; if (growlPh >= 1) growlPh -= 1;
                    const double fade = clampv ((t - 0.2) / 0.4, 0.0, 1.0), vib = c.vib > 1.0e-3 ? std::sin (phys::kTau * vibPh) * fade : 0.0;
                    const double white = nz(); nzLp += nA * (white - nzLp); nzLp2 += nB * (nzLp - nzLp2); const double air = nzLp - nzLp2;
                    const double gr = c.growl > 1.0e-3 ? c.growl * (0.42 * std::sin (phys::kTau * growlPh) + 0.9 * nzLp2) : 0.0;
                    const double pm = c.gamma * press * (1.0 + gr) * (1.0 + 0.0009 * c.vib * vib) + drive;
                    chiff *= chA; kick *= kA; if (kick < 1.0e-8) kick = 0;
                    const double P = P0 * (1.0 - 5.7762e-4 * c.vib * vib); wake = 0;
                    if (wakePh < 1.0 && hold == 0) { wake = wakeAmp * std::sin (phys::kTau * wakePh); wakePh += slot / P; }          // the first push of air is one wave of the note, so that low notes need not grow out of the noise
                    const double y = kind == kFlute ? flute (P, pm, air) : kind == kLip ? lips (P, pm, air) : reed (P, pm, air);
                    o[q] = y; w[q] = air * c.hissOut * press * (0.4 + std::min (1.0, flow)) + chiff * air * 0.9;
                }
                float y = over == 2 ? half.run (o[0], o[1]) : (float) o[0]; const float a = over == 2 ? half2.run (w[0], w[1]) : (float) w[0];
                hearing[i] = y;
                double z = y; if (c.mute > 1.0e-3) { mute.run (z, muteC); z = z * (1.0 - 0.93 * c.mute) + mute.bp * muteC.k * 1.5 * c.mute; }
                double r = z - oX + 0.9985 * oY; oX = z; oY = r; if (std::abs (oY) < 1.0e-15) oY = 0;
                const float out = phys::softOut ((float) (r * c.out));
                b.outL[i] = phys::softOut (out + a * (float) c.out); b.outR[i] = phys::softOut (out + 0.8f * a * (float) c.out); pk = std::max (pk, std::abs (b.outL[i]));
            }
            c = d; tubeNow = tubeRatio;
            ear.block (hearing, kBlock, sr, (b.pitchHz != nullptr ? (double) b.pitchHz[kBlock / 2] : 261.63) * tubeRatio * slot * phys::bendOf (b.fm, 0.15), blow && hold == 0 && press > 0.5, 140.0);
            if (! (std::abs (bellLp) < 50.0) || ! std::isfinite (h) || ! std::isfinite (hv)) { std::fill (mem.begin(), mem.end(), 0.0f); bellLp = holeLp = sideLp = dcX = dcY = apX = hv = jetLp = 0; h = 1; }
            for (double* v : { &bellLp, &holeLp, &sideLp, &dcX, &dcY, &apX, &nzLp, &nzLp2, &jetLp, &chiff, &click }) if (std::abs (*v) < 1.0e-15) *v = 0.0;
            outPk = std::max (pk, outPk * 0.9f); hush.block (pk, blow || b.excite != nullptr || press > 1.0e-3 || hold > 0, kBlock);
        }

        // tie Vocode: the source sent through the pipe
        void bodyFilter (const float* in, float* out, int n) override
        {
            const double P = phys::clampv (sr / std::max (1.0, note * tubeRatio), 4.0, body.m - 8.0), w = phys::kTau / P, a = std::exp (-phys::kTau * std::min (sr * 0.4, std::max (2500.0, 6.0 * note)) / sr);
            const double g = std::min (0.97, std::pow (10.0, -3.0 / (0.25 * std::max (30.0, note)))) , len = std::max (3.0, P - phys::poleDelay (a, w)), gi = std::sqrt (1.0 - g * g) * 0.85;
            for (int i = 0; i < n; ++i)
            {
                bodyLp = body.read (len) + a * (bodyLp - body.read (len)); double y = phys::clampv (in[i], -8.0f, 8.0f) * gi + g * bodyLp; if (std::abs (y) < 1.0e-14) y = 0; body.write (phys::clampv (y, -14.0, 14.0)); out[i] = phys::softOut ((float) y);
            }
            if (std::abs (bodyLp) < 1.0e-15) bodyLp = 0;
        }
        void bands (float out[kBands]) const override
        {
            for (int j = 0; j < kBands; ++j) out[j] = 0.0f;
            for (int n = 1; n <= 40 && n * note < 12000.0; ++n) { const int j = (int) (std::log (std::max (1.0, n * note / 80.0)) / std::log (150.0) * kBands); out[phys::clampv (j, 0, kBands - 1)] += outPk * 0.5f / (float) n; }
        }
        // a: pressure from mouth to bell; b: flow; pt: the holes (x = place in the pipe, y = 1 open, s = size); pos: the reed's or lips'
        // opening, 0 shut .. 1; for the flute where the jet strikes, 0.5 = on the edge
        void view (SpiritView& v) const override
        {
            constexpr int K = 96; v.na = v.nb = K; v.level = outPk; v.pos = (float) phys::clampv (opening, 0.0, 1.0);
            const double span = std::max (4.0, c.L1);
            for (int i = 0; i < K; ++i)
            {
                const double x = (i + 0.5) / K, go = bore.near (1.0 + std::min (span * x * 0.5, bore.m - 3.0)), back = (kind == kReed ? -1.0 : 1.0) * bore.near (1.0 + std::min (span * (1.0 - x * 0.5), bore.m - 3.0));
                v.a[(size_t) i] = (float) phys::clampv ((go + back) * 0.6, -1.0, 1.0); v.b[(size_t) i] = (float) phys::clampv ((go - back) * 0.6, -1.0, 1.0);
            }
            v.np = kind == kLip ? 0 : 7;
            for (int i = 0; i < v.np; ++i) { const double o = phys::clampv (c.holes - (6 - i), 0.0, 1.0); v.pt[(size_t) i] = { (float) (0.42 + 0.075 * i), (float) o, (float) (0.5 + 0.05 * i), 0.0f }; }
        }

    private:
        static constexpr double kLow = 13.0; static constexpr int kSteep = 256;
        // what moves inside a block, all doubles so that one loop glides them all
        struct Set
        {
            double P = 0, gamma = 0, vib = 0, growl = 0, hiss = 0, hissOut = 0, holes = 0, mute = 0, out = 0;
            double L1 = 100, bellA = 0.5, g = 0.95, holeMix = 0, holeLen = 10, beta = 0.3, ghost = 0;                     // the pipe
            double zeta = 0.4, om = 0.1, q = 0.5, knock = 0, tip = 0, x0 = 0.1, theta = 0.5, slope = 8, jet = 0.05, lean = 0.1, ap = 0, brass = 0, Pfix = 1, edge = 0.8;
            static constexpr int kN = 30;
        };
        static_assert (sizeof (Set) == Set::kN * sizeof (double), "Set: count its fields");
        struct Svf { double g = 0, k = 1, a1 = 1, a2 = 0, a3 = 0, s1 = 0, s2 = 0, bp = 0;
            void set (double sr, double f, double q) { g = std::tan (phys::kPi * phys::clampv (f, 10.0, sr * 0.45) / sr); k = 1.0 / q; a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
            void run (double x, const Svf& e) { const double v3 = x - s2, v1 = e.a1 * s1 + e.a2 * v3, v2 = s2 + e.a2 * s1 + e.a3 * v3; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; bp = v1; if (std::abs (s1) < 1e-15) s1 = 0; if (std::abs (s2) < 1e-15) s2 = 0; } };

        void attack()
        {
            age = 0; wakePh = 0; wakeAmp = kind == kReed ? 0.0 : (onset == 0 ? 0.22 : 0.05); kick = onset == 0 ? 1.0 : 0.0; chiff = c.knock * (onset == 0 ? 1.0 : 0.4) * vel;
            if (kind == kReed && onset == 0) hv = -c.knock * 0.5 * c.om;           // the tongue slaps the reed shut
        }
        void tongue (double, int at) { hold = at * over + (int) (0.012 * R); chiff = 0; retongue = true; on = true; released = false; hush.reset(); age = 0; }

        void control (const SpiritBlock& b)
        {
            using phys::clampv;
            const int k = clampv ((int) (b.opt[0] + 0.5f), 0, 2);
            if (k != kind)
            {
                if (kind >= 0) { std::fill (mem.begin(), mem.end(), 0.0f); bellLp = holeLp = sideLp = dcX = dcY = apX = hv = jetLp = 0; h = 1; ear.reset(); press = 0; }
                kind = k; first = first || on; fresh = true;
            }
            onset = legato ? 1 : clampv ((int) (b.opt[1] + 0.5f), 0, 2);
            rise = onset == 1 ? 0.03 : onset == 2 ? 0.09 : kind == kFlute ? 0.008 : 0.004;
            const double hz = b.pitchHz != nullptr ? clampv ((double) b.pitchHz[kBlock - 1], 4.0, 20000.0) : 261.63; note = hz;
            const double len = clampv (b.dial[2], -12.0f, 12.0f); int ob = clampv ((int) (b.opt[2] + 0.5f), 0, 3);
            const double top = std::min (R * 0.12, 9000.0); while (ob > 0 && hz * phys::semis (len) * (ob + 1) > std::min (top, 5000.0)) --ob;
            const double p = clampv (b.dial[0] * (kind == kFlute ? 6.25f : 1.0f), 0.0f, 10.0f), cone = clampv (b.dial[3] * 0.01f, 0.0f, 1.0f), bell = clampv (b.dial[4], 10.0f, 300.0f) * (kind == kFlute ? 3.0 : 1.0), holes = clampv (b.dial[5], 0.0f, 7.0f);          // (a flute's foot is narrow: 33 mm there is 100 mm here)
            const double tone = clampv (b.dial[6], 0.0f, 1200.0f), open = clampv (b.dial[7], 0.05f, 15.0f), damp = clampv (b.dial[8] * 0.01f, 0.0f, 1.0f), slap = clampv (b.dial[9] * 0.01f, 0.0f, 1.0f);
            const double hiss = clampv (b.dial[10] * 0.01f, 0.0f, 1.0f), growl = clampv (b.dial[11] * 0.01f, 0.0f, 1.0f), tip = clampv (b.opt[3] * 0.01f, 0.0f, 1.0f), mass = clampv (b.opt[4] * 0.01f, 0.0f, 1.0f);
            vibHz = 5.3 * std::exp2 (clampv (b.opt[5], -50.0f, 50.0f) / 50.0);          // Vibrato speed: an octave either way of 5.3 Hz
            const double force = 0.80 + 0.25 * vel, loud = std::pow (std::max (0.001, vel), 1.1);

            d.vib = clampv (b.dial[1], 0.0f, 100.0f); d.growl = growl * growl * 0.9 + growl * 0.1; d.holes = kind == kLip ? 0.0 : holes; d.mute = kind == kLip ? clampv (b.dial[5] * 0.01f, 0.0f, 1.0f) : 0.0; d.knock = slap;
            // the pipe: over-blowing plays the tube at a multiple of the note; a little of the full length stays in it
            tubeRatio = phys::semis (len) * (ob + 1); d.ghost = ob > 0 ? 0.10 : 0.0; extra = ob;
            const double f = std::min (hz * tubeRatio, top), P = R / std::max (f, kLow), w0 = phys::kTau / P; d.P = P;
            const double aim = hz * (ob + 1) * clampv (tone > 0 ? tone / 220.0 : 1.0, 0.27, 5.5);
            if (kind == kLip) { slot = std::min (4.0, std::max (1.0, std::floor (aim / f + 0.45))); while (slot > 1 && slot * f > top) slot -= 1; } else slot = 1.0;
            const double w = std::min (w0 * slot, 2.5);          // the filters' delay is taken out at the partial that sounds
            double fc = std::max ((kind == kFlute ? 2600.0 : 1500.0) * std::pow (100.0 / bell, 0.6) * (kind == kLip ? 1.3 : 1.0), f * (kind == kLip ? std::max (5.0, 3.0 * slot) : 3.5) * std::pow (100.0 / bell, 0.35));
            if (kind == kFlute) fc *= std::pow (10.0, (0.3 - damp) * 0.9) * std::pow (3.0, cone - 0.5);
            const double a = std::exp (-phys::kTau * std::min (fc, R * 0.42) / R); d.bellA = a;
            // open holes: above their own cutoff the wave runs on past them to the bell and comes back late
            d.holeMix = kind == kLip ? 0.0 : 0.42 * (1.0 - std::exp (-0.45 * holes)); d.holeLen = clampv (P * (0.05 + 0.035 * holes), 1.0, P * 0.4);
            double phase = 0.0;
            {
                const double re0 = (1 - a) * (1 - a * std::cos (w)) / (1 - 2 * a * std::cos (w) + a * a), im0 = -(1 - a) * a * std::sin (w) / (1 - 2 * a * std::cos (w) + a * a);          // the bell's low pass
                const double hr = 1 - re0, hi = -im0, dr = std::cos (w * d.holeLen), di = -std::sin (w * d.holeLen);
                const double re = re0 + d.holeMix * (hr * dr - hi * di), im = im0 + d.holeMix * (hr * di + hi * dr); phase = -std::atan2 (im, re) / w;
            }
            const double keyT = choked ? 0.05 : released ? 0.12 : 0.0; const double xT = keyT > 0 ? std::pow (10.0, -3.0 / (keyT * std::max (f, 20.0))) : 1.0; xg += (xT - xg) * 0.3;
            d.Pfix = 1.0; d.hiss = hiss * hiss * 0.5 + hiss * 0.08; d.hissOut = d.hiss * 0.5;
            if (kind == kReed)
            {
                const double need = 4.6 * std::pow (1.35, 2.0 * (tone * 0.01 - 0.5)); d.gamma = 0.97 * (1.0 - std::exp (-std::pow (p * force / need, 0.6)));
                d.beta = 0.5 - 0.33 * std::pow (cone, 0.8); d.zeta = clampv (0.50 * std::pow (open / 0.6, 0.45), 0.26, 1.15) * std::sqrt (std::max (0.4, 2.0 * std::sqrt (d.beta * (1 - d.beta))));
                const double fr = std::max ((1300.0 + 2200.0 * clampv (tone * 0.01, 0.0, 1.0)) * (1.0 - 0.6 * mass), (5.2 - 2.0 * mass) * f); d.om = std::min (phys::kTau * fr / R, 0.9); d.q = 0.5 * std::pow (3.2, damp); d.tip = tip;
                d.g = 0.965 * xg; const double lag = std::min (0.12 * P, 1.7 * d.zeta * d.q / d.om * std::pow (d.beta / 0.28, 1.5) - 1.0);          // the reed answers late, and the pipe seems longer by that
                d.L1 = clampv ((1.0 - d.beta) * P - phase - lag, 3.0, bore.m - 8.0);
                d.out = 0.50 * loud * clampv (std::pow (hz / 130.0, 0.10), 0.85, 1.4);
            }
            else if (kind == kLip)
            {
                // the lips rest near 0.68 of a partial of the tube and the pressure drives them up to it; Tension 220 Hz is the note itself
                const double fl = slot * f * clampv (1.0 + 0.12 * (aim / (slot * f) - 1.0), 0.94, slot > 3.5 ? 1.0 : 1.04);          // between two partials the tube wins, as it does for a player
                d.Pfix = phys::semis (0.32 * (slot - 1.0));          // on a higher partial the lips pull further: a first guess, the ear does the rest
                d.gamma = 1.9 * (1.0 - std::exp (-p * force / 3.4)); d.om = std::min (phys::kTau * (std::max (0.68, 1.0 - 0.75 / slot) - 0.06 * std::max (0.0, d.gamma - 1.0)) * fl / R, 0.9); d.q = 0.0165 * std::pow (12.0, damp) * (1.0 + mass) / std::sqrt (slot); d.x0 = 0.02 + 0.05 * tip;
                d.zeta = clampv (0.60 * std::pow (open / 1.4, 0.5), 0.2, 1.1); d.g = 0.965 * xg; d.L1 = clampv (P - phase, 3.0, bore.m - 8.0); d.brass = (0.15 + slap) * (1.0 - 0.8 * cone) * d.gamma; d.knock = 0.3 * slap;
                d.out = 0.45 * loud * clampv (std::pow (220.0 / hz, 0.13), 0.94, 1.7);
            }
            else
            {
                const double e = clampv (std::pow (open / 6.0, 0.5) * std::pow (2.5 / std::max (0.15, p), 0.22), 0.6, 1.35); d.theta = 0.5 * (e < 1 ? std::pow (e, 0.75) : std::pow (e, 0.6)); d.gamma = clampv (p / 2.5, 0.0, 4.0); d.gamma = 1.6 * d.gamma / (0.6 + d.gamma) * (0.75 + 0.3 * vel);
                d.g = std::min (0.94, 0.975 - 0.05 * damp) * xg; const double lose = 1.0 - d.g * phys::poleGain (a, w) * (1.0 - d.ghost * 0.0);
                d.tip = clampv (0.6 * std::pow (0.05, mass), std::min (0.6, 2.5 * w), 0.6); d.slope = 9.0 * std::pow (0.12, tone * 0.01 - 0.5) * (0.6 + 0.4 * d.gamma); d.jet = 0.62 * std::max (0.05, lose); d.lean = 0.03 + 0.12 * cone + 0.08 * tip; d.knock = slap * 2.5;
                d.ap = -0.45 * cone; d.edge = 1.5 - 1.2 * tone * 0.01 * 0.8 + 0.6 * (cone - 0.5); d.edge *= 1.0 + 0.28 * holes; d.L1 = clampv (P - phase - phys::passDelay (d.ap, w), 3.0, bore.m - 8.0);
                d.brass = 1.0 - std::exp (-phys::kTau * std::max (3.0 * f, 1200.0 * std::pow (100.0 / bell, 0.8)) / R); d.q = (0.08 + 0.34 * cone * cone) * std::pow (10.0, 0.3 - damp);
                d.hiss *= 1.6; d.hissOut *= 1.3; d.out = 0.50 * loud;
            }
            if (d.mute > 1.0e-3 && d.mute != lastMute) { muteC.set (sr, 1300.0 + 500.0 * d.mute, 1.6); lastMute = d.mute; }
            // the lips move on to another partial: the pipe's settings change place over some 40 ms instead of at once
            if (fresh || kind != kLip) { slotWas = slot; move = 1.0; }
            else if (slot != slotWas) { slotWas = slot; move = 0.0; }
            if (move < 1.0)
            {
                move = std::min (1.0, move + kBlock / (0.04 * sr)); const double k = move * move; double* to = &d.P; const double* from = &c.P;
                for (int i = 0; i < Set::kN; ++i) to[i] = from[i] + (to[i] - from[i]) * k;
            }
            if (fresh) { c = d; tubeNow = tubeRatio; fresh = false; }
            if (retongue && hold == 0) { retongue = false; attack(); }
        }

        // the far end: the bell sends the lows back, open holes let the highs run on; returns the reflected wave (before its sign)
        inline double farEnd (double P)
        {
            const double L = phys::clampv (c.L1 * P / c.P, 3.0, bore.m - 8.0); double x = bore.read (L);
            if (c.ghost > 1.0e-4) x += c.ghost * (bore.near (std::min (bore.m - 4.0, L + P * extra)) - x);
            bellLp = x + c.bellA * (bellLp - x); away = x - bellLp; double y = bellLp;
            if (c.holeMix > 1.0e-4) y += c.holeMix * lateAway (c.holeLen);
            hist[hw] = (float) away; hw = (hw + 1) & 2047;
            return y * c.g * (1.0 - 0.17 * c.holeMix);
        }
        double lateAway (double n) const { const double x = std::min (n, 2040.0); const int i = (int) x; const double f = x - i, p = hist[(hw - 1 - i) & 2047]; return p + (hist[(hw - 2 - i) & 2047] - p) * f; }
        // flow through a slit of opening e, driven by the drop D before the flow's own back pressure: root |drop|
        static double slit (double e, double D) { const double m = std::abs (D), r = 0.5 * (-e + std::sqrt (e * e + 4.0 * m)); return (D < 0 ? -e : e) * r; }

        double reed (double P, double pm, double air)
        {
            const double bP = phys::clampv (c.beta * P, 3.0, side.m - 8.0), r1 = -farEnd (P), r2 = -0.985 * c.g / 0.965 * (sideLp += 0.8 * (side.read (std::max (3.0, bP - 0.25)) - sideLp));
            const double ph = r1 + r2, drop = pm * (1.0 + c.hiss * 2.2 * air) - ph, u = slit (c.zeta * h, drop), pr = ph + u;
            // the reed: a spring that the drop shuts; stiffer near the lay with Tip
            const double diff = pm - pr, x = phys::clampv (diff, -0.6, 1.6), aim = 1.0 - (c.tip > 0 && x > 0 ? x * (1.0 + c.tip * (0.45 - 0.5 * x)) : x);
            hv = (hv + c.om * c.om * (aim - h)) / (1.0 + 2.0 * c.q * c.om); h += hv; click *= 0.6;
            if (h < 0.0) { h = 0.0; click += c.knock * std::min (1.0, -hv / c.om) * 0.7; hv *= -0.1 * c.knock; }
            h = std::min (h, 1.8); opening = h; flow = std::abs (u);
            const double push = u + kick * c.knock * 0.05 + click * c.knock * 0.12;
            bore.write (lim (r2 + push)); side.write (lim (r1 + push));
            return 0.45 * pr + 1.1 * away + click * 0.35 * c.knock;
        }
        double lips (double P, double pm, double air)
        {
            const double ret = dcBlock (farEnd (P)), D = pm * (1.0 + c.hiss * 1.5 * air) - 2.0 * ret, e = c.zeta * std::max (0.0, h), u = slit (e, D), pr = 2.0 * ret + u;
            jetEnv = std::max (std::abs (ret), jetEnv * 0.9998); const double om = c.om * (1.0 + 0.10 * std::max (0.0, 1.0 - jetEnv * 3.0));          // the lips start a little tighter: the note speaks sooner
            hv = (hv + om * om * (c.x0 + 0.4 * (pm - pr) - h)) / (1.0 + 2.0 * c.q * om); h += hv; if (h < -0.3) { h = -0.3; hv *= -0.2; } h = std::min (h, 4.0);
            opening = 0.6 * std::max (0.0, h); flow = std::abs (u); bore.write (lim (ret + u + kick * 0.05 + wake));
            // loud waves lean over on their way down the tube
            double s = away * 1.6 + 0.22 * (bellLp + away); const double k = R / 48000.0;
            for (auto& l : steep) { l.write (s); s = l.near (phys::clampv ((10.0 - c.brass * 9.0 * s) * k, 1.0, kSteep - 4.0)); }
            return s * 1.5;
        }
        double flute (double P, double pm, double air)
        {
            double ret = farEnd (P); { const double y = c.ap * ret + apX; apX = ret - c.ap * y; ret = dcBlock (y); }
            side.write (lim (ret));
            const double v = side.near (1.0 + phys::clampv (c.theta * P, 1.0, side.m - 4.0)), rough = c.hiss * 1.1 * air + chiff * air * 1.6;
            const double z = c.slope * (-v / std::max (0.35, pm) + c.lean * std::min (1.0, jetEnv * 1.6)) + rough, j = phys::bend (z);
            jetEnv = std::max (std::abs (ret), jetEnv * 0.9998); const double grow = 1.0 + 5.0 * std::max (0.0, 1.0 - jetEnv * 5.0);          // a player blows a note on faster than the steady jet could
            jetLp += c.tip * (j - jetLp); opening = 0.5 + 0.5 * jetLp; flow = pm;
            bore.write (lim (ret + c.jet * grow * pm * jetLp + kick * 0.02 * press + wake));
            holeLp += c.brass * (jetLp - holeLp);          // the mouth radiates the jet's edges: a wide bell and a cone let more of them out
            return 0.75 * ret + c.edge * away + c.q * std::min (1.0, pm) * (jetLp - holeLp);
        }
        double dcBlock (double x) { const double y = x - dcX + dcR * dcY; dcX = x; dcY = y; return y; }
        static double lim (double x) { const double y = x > 4.0 ? 4.0 : x < -4.0 ? -4.0 : x; return std::abs (y) > 1.0e-14 ? y : 0.0; }

        double sr = 48000.0, R = 96000.0; int over = 2; std::vector<float> mem; phys::Line bore, side, body, steep[2]; float hist[2048] {}; int hw = 0;
        phys::Half half, half2; phys::Ear ear; phys::Hush hush; phys::Ease ease; fgd::Rng rng; fgd::Noise nz; Svf mute, muteC; Set c, d;
        double vibHz = 5.3; int kind = -1, onset = 0, extra = 0, hold = 0; bool on = false, legato = false, released = false, choked = false, first = true, fresh = true, retongue = false;
        double vel = 1, note = 261.63, tubeRatio = 1, tubeNow = 1, slotWas = 1, move = 1, slot = 1, press = 0, rise = 0.004, age = 0, h = 1, hv = 0, bellLp = 0, holeLp = 0, sideLp = 0, away = 0, dcX = 0, dcY = 0, dcR = 0.9995, apX = 0;
        double wake = 0, wakePh = 1, wakeAmp = 0, jetEnv = 0, nzLp = 0, nzLp2 = 0, growlPh = 0, growlHz = 27, vibPh = 0, chiff = 0, click = 0, kick = 0, jetLp = 0, oX = 0, oY = 0, bodyLp = 0, xg = 1, opening = 0, flow = 0, lastMute = -1; float outPk = 0;
    };
}
