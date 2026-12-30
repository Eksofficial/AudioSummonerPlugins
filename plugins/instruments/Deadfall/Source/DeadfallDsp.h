#pragma once

// Deadfall's kit engine: one machine (or four) behind the Summoner Kit's Dsp contract.
//  - MIDI notes play the machine at the sample they fall on, with no latency. One voice: the last key wins, and with Glide a
//    key pressed over another slides there without a new hit. Four voices: the same key strikes the same machine again.
//  - The echo (the machine's own spring as a dispersive delay) and the yard (six damped feedback lines) are shared.
//  - The low note stays in the middle. Width spreads the rubble, the splash, the bell's partials, the echo and the yard. On a 5.1 or
//    7.1 track the hit sits across the front with some of it in the centre, the rubble and the yard come from all round, and the kit's LFE Send feeds the sub.
//  - The window reads the motion of the machine that was struck last from Trace (a lock-free history).

#include <atomic>
#include <bitset>
#include <vector>
#include "SkInstrument.h"
#include "SkSpatial.h"
#include "SkSteps.h"
#include "DeadfallMachine.h"
#include "DeadfallParams.h"

namespace dfl
{
    // the machine's own spring as an echo: high notes travel slower down the wire, so every hit chirps
    struct SpringEcho
    {
        struct Line { double a = 0.6, lp = 0.0, l2 = 0.0, dc = 0.0; int n = 0, zi = 0, i = 0; double z[66 * 4] {}; std::vector<double> b; };
        Line ln[2]; double energy = 0.0;
        void prepare (double sr)
        {
            ln[0].a = 0.62; ln[0].n = 58; ln[0].b.assign ((size_t) std::lround (0.047 * sr), 0.0);
            ln[1].a = 0.58; ln[1].n = 66; ln[1].b.assign ((size_t) std::lround (0.0613 * sr), 0.0);
            k1 = 1.0 - std::pow (1.0 - 0.42, 48000.0 / sr); k2 = 1.0 - std::pow (1.0 - 0.016, 48000.0 / sr);
            reset();
        }
        void reset() { for (auto& s : ln) { s.lp = s.l2 = s.dc = 0.0; s.zi = s.i = 0; for (auto& q : s.z) q = 0.0; std::fill (s.b.begin(), s.b.end(), 0.0); } energy = 0.0; }
        inline void process (double in, double& l0, double& l1)
        {
            double o[2];
            for (int e = 0; e < 2; ++e)
            {
                auto& s = ln[e];
                double y = in * 0.5 - s.b[(size_t) s.i] * 0.62;
                for (int k = 0; k < s.n; ++k) { double& zz = s.z[k * 4 + s.zi]; const double u = zz, v = y - s.a * u; zz = v; y = s.a * v + u; }
                s.zi = (s.zi + 1) & 3;
                s.lp += (y - s.lp) * k1; s.l2 += (s.lp - s.l2) * k1; s.dc += (s.l2 - s.dc) * k2;
                o[e] = s.l2 - s.dc; if (std::abs (o[e]) < 1.0e-18) o[e] = 0.0;
                s.b[(size_t) s.i] = o[e]; if (++s.i >= (int) s.b.size()) s.i = 0;
            }
            l0 = o[0]; l1 = o[1]; const double w = l0 + l1; energy = energy * 0.9999 + w * w * 0.0001;
        }
        double k1 = 0.42, k2 = 0.016;
    };

    // the low cut: 24 dB an octave on every speaker alike, glides when it is moved, and is left out altogether at the bottom of its dial
    struct LowCut
    {
        double sr = 48000.0, ease = 0.001, at = 0.0, want = 0.0, fade = 0.0, g = 0.0, z[8][4] {}; unsigned turn = 0;
        void prepare (double r) { sr = r; ease = 1.0 - std::exp (-1.0 / (0.012 * sr)); reset(); }
        void reset() { for (auto& c : z) for (auto& q : c) q = 0.0; at = want; fade = want > 0.0 ? 1.0 : 0.0; tune(); }
        void set (double hz) { want = hz < 15.5 ? 0.0 : hz; }
        void tune() { g = std::tan (kTau * 0.5 * std::max (5.0, at) / sr); }
        inline void process (double* o)
        {
            if (want <= 0.0 && fade <= 0.0) return;
            if (at <= 0.0) { at = want; tune(); }
            fade += ((want > 0.0 ? 1.0 : 0.0) - fade) * ease; if (want > 0.0) at += (want - at) * ease; if ((++turn & 15) == 0) tune();
            if (want <= 0.0 && fade < 1.0e-4) { fade = at = 0.0; for (auto& c : z) for (auto& q : c) q = 0.0; return; }
            static constexpr double k[2] = { 1.847759, 0.765367 };
            for (int c = 0; c < 8; ++c)
            {
                double x = o[c]; for (int s = 0; s < 2; ++s) { double* q = z[c] + s * 2; const double hi = (x - (g + k[s]) * q[0] - q[1]) / (1.0 + g * (g + k[s])), bp = g * hi + q[0], lp = g * bp + q[1]; q[0] = g * hi + bp; q[1] = g * bp + lp; x = hi; }
                if (std::abs (z[c][0]) + std::abs (z[c][1]) + std::abs (z[c][2]) + std::abs (z[c][3]) < 1.0e-14) for (auto& q : { 0, 1, 2, 3 }) z[c][q] = 0.0;
                o[c] += (x - o[c]) * fade;
            }
        }
    };

    // a small open-air tail: six damped feedback lines, read with four sign patterns so that every speaker hears its own
    struct Yard
    {
        struct Line { std::vector<double> b; int i = 0; double lp = 0.0, g = 0.0; };
        Line ln[6]; double lpIn = 0.0, energy = 0.0, len = -1.0, rate = 48000.0, k1 = 0.35, k2 = 0.55;
        void prepare (double sr)
        {
            static const double L[6] = { .0297, .0371, .0411, .0437, .0533, .0617 };
            rate = sr; for (int i = 0; i < 6; ++i) ln[i].b.assign ((size_t) std::lround (L[i] * sr * 1.35), 0.0);
            k1 = 1.0 - std::pow (0.65, 48000.0 / sr); k2 = 1.0 - std::pow (0.45, 48000.0 / sr); len = -1.0; reset();
        }
        void reset() { for (auto& q : ln) { std::fill (q.b.begin(), q.b.end(), 0.0); q.i = 0; q.lp = 0.0; } lpIn = energy = 0.0; }
        void setLength (double t60) { if (t60 == len) return; len = t60; for (auto& q : ln) q.g = std::pow (10.0, -3.0 * (double) q.b.size() / (t60 * rate)); }
        inline void process (double in, double* o4)
        {
            static constexpr double sg[4][6] = { { 1, -1, 1, -1, 1, -1 }, { 1, 1, -1, -1, 1, -1 }, { 1, -1, -1, 1, -1, 1 }, { -1, 1, 1, -1, -1, 1 } };
            lpIn += (in - lpIn) * k1;
            double o[6], sum = 0.0; for (int i = 0; i < 6; ++i) { o[i] = ln[i].b[(size_t) ln[i].i]; sum += o[i]; }
            sum /= 3.0;
            for (int i = 0; i < 6; ++i)
            {
                auto& q = ln[i]; q.lp += ((o[i] - sum) * q.g - q.lp) * k2; if (std::abs (q.lp) < 1.0e-18) q.lp = 0.0;
                q.b[(size_t) q.i] = lpIn * 0.5 + q.lp; if (++q.i >= (int) q.b.size()) q.i = 0;
            }
            for (int c = 0; c < 4; ++c) { o4[c] = 0.0; for (int i = 0; i < 6; ++i) o4[c] += o[i] * sg[c][i]; }
            energy = energy * 0.9999 + o4[0] * o4[0] * 0.0001;
        }
    };

    // The motion of the machine the window shows, one step every 1/1500 s: written by the audio thread, read by the window.
    // (single numbers, each written whole; a reader that is overtaken only draws a slightly newer position)
    struct Trace
    {
        static constexpr int kSteps = 8192, kEvents = 64;
        std::atomic<float> x[3][kSteps] {}, wave[kSteps] {};
        std::atomic<std::uint32_t> at { 0 }, evAt { 0 };
        std::atomic<std::uint32_t> evStep[kEvents] {}; std::atomic<int> evKind[kEvents] {}; std::atomic<float> evValue[kEvents] {};
        void step (const double* pos, float w)
        {
            const auto i = at.load (std::memory_order_relaxed); const auto q = i % kSteps;
            for (int c = 0; c < 3; ++c) x[c][q].store ((float) pos[c], std::memory_order_relaxed);
            wave[q].store (w, std::memory_order_relaxed); at.store (i + 1, std::memory_order_release);
        }
        void event (int kind, float value)
        {
            const auto i = evAt.load (std::memory_order_relaxed); const auto q = i % kEvents;
            evStep[q].store (at.load (std::memory_order_relaxed), std::memory_order_relaxed); evKind[q].store (kind, std::memory_order_relaxed); evValue[q].store (value, std::memory_order_relaxed);
            evAt.store (i + 1, std::memory_order_release);
        }
    };

    class Dsp
    {
    public:
        static constexpr int kVoices = 4;
        static constexpr double kStepRate = 1500.0;
        // events from the window (SkProcessor::postEvent): evStrike (note, velocity 0..1), evOff (note), evGrab (x), evLetGo, evPanic
        enum Event { evStrike = 1, evOff, evGrab, evLetGo, evPanic };

        struct View
        {
            int motion = 0, note = 31, voices = 0, format = 0;
            float height = 1.0f, hum = 0.0f, reduction = 1.0f, hz = 49.0f, bpm = 120.0f;
        };

        Dsp() { steps.tuned = true; }
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine with `dsp = pristine`: silence and the clean copy's takes; nothing is allocated
        Dsp& operator= (const Dsp& o) { if (this != &o) { reset(); seed = o.seed; count = 0; } return *this; }

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0;
            for (auto& m : voice) m.prepare (rate);
            echo.prepare (rate); yard.prepare (rate); cut.prepare (rate); player.prepare (rate);
            smooth = 1.0 - std::exp (-1.0 / (0.008 * rate)); limC = std::pow (0.9997, 48000.0 / rate); subC = 1.0 - std::exp (-kTau * 90.0 / rate);
            hop = std::max (1, (int) std::lround (rate / kStepRate));
            reset();
        }
        void reset()
        {
            for (auto& m : voice) m.reset();
            echo.reset(); yard.reset(); cut.reset(); pool.reset(); player.reset(); nWait = 0; nHeld = 0; shown = 0; env = 0.0; sub1 = sub2 = 0.0; hopN = 0; hopPk = 0.0f; count = 0; snap = true; slid = porta = false; byHand.reset(); fallShare = landIn = -1.0; for (auto& t : thrown) t.clear(); bend = 0.0; redHold = 1.0;
        }
        void regenerate (unsigned int s) { seed = s ? s : 0x9e3779b9u; count = 0; }
        void setOutput (sk::OutMode m, double lfeSend) { format = m == sk::OutMode::surround71 ? 2 : m == sk::OutMode::surround51 ? 1 : 0; lfe = std::clamp (lfeSend, 0.0, 1.0); }
        void setTransport (double b, double ppq, bool playing)
        {
            if (b > 1.0 && std::isfinite (b)) bpm = b;
            // a weight that falls lands on its step: its hit comes early by the time it is in the air (Tumble lands at once)
            player.lead = live.fall && live.fallKind != 3 ? live.beat * bpm / 60.0 : 0.0;
            player.begin (steps, bpm, ppq, playing);
        }
        // the step sequencer's pattern (SkSteps.h): the window writes it, it is saved with the session and presets bring their own (Traits presetPattern)
        sk::steps::Pattern& pattern() const { return steps; }
        double stepLead() const { return player.lead; }
        std::string saveExtra() const { return steps.save(); }
        bool loadExtra (const std::string& s) { steps.load (s); return true; }
        void command (int) {}
        int getLatencySamples() const { return 0; }

        void setParams (const float* v)
        {
            std::copy (v, v + kNumParams, raw); live = toPars (v, bpm);
            for (int i = 0; i < kVoices; ++i) { if (! thrown[i].any) keepShape (own[i], live); else { float w[kNumParams]; scattered (i, w); keepShape (own[i], toPars (w, bpm)); } }
            float all[kNumParams]; if (thrown[shown].any) { scattered (shown, all); v = all; }
            four = v[pVoices] > 0.5f; glide = v[pGlide] * 0.001; velSens = v[pVelocity] / 100.0; takes = (int) (v[pTakes] + 0.5f); tune = v[pTune];
            tEcho = v[pEcho] / 100.0; tYard = v[pYard] / 100.0; tWidth = v[pWidth] / 100.0; tGain = 0.8 * std::pow (10.0, v[pVolume] / 20.0);
            yard.setLength (v[pYardTime]);
            for (auto& m : voice) m.setGlide (slid ? std::max (glide, kSlide) : glide);
            cut.set (v[pLowCut]);
            if (snap) { cut.reset(); gEcho = tEcho; gYard = tYard; gWidth = tWidth; gGain = tGain; snap = false; }
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            switch (type)
            {
                case 1:
                    if (d2 > 0)
                    {
                        byHand.set ((size_t) (d1 & 127));
                        if (porta && slideOn (d1)) break;                       // portamento on (CC 65): a key over a held one slides without Glide, as a sliding step does
                        if (fallShare >= 0.0) { landIn = fallShare * live.beat; fallShare = -1.0; }
                        noteOn (d1, 1.0 - velSens * (1.0 - d2 / 127.0)); landIn = -1.0; break;
                    }
                    [[fallthrough]];
                case 2: byHand.reset ((size_t) (d1 & 127)); noteOff (d1); break;
                case 3: allOff(); break;
                case 4:
                    if (d1 == 65) porta = d2 >= 64;
                    if (d1 == kFallTime) fallShare = d2 / 127.0;                // how much of its fall the next hit has: a pattern dragged out as MIDI
                    break;
                case 5: bend = (d1 - 8192) / 8192.0 * 2.0; for (int i = 0; i < kVoices; ++i) if (voice[i].isAwake()) voice[i].bendTo (hzOf (noteOf[i])); break;
                default: break;
            }
        }
        // the window's events wait for the next sample: the kit hands them over before it gives the engine the block's settings, and a
        // button that changes a setting and strikes has to be heard with the new one
        void event (int type, float a, float b, float) { if (type == evPanic) { runEvents(); apply (type, a, b); return; } if (nWait == kWait) runEvents(); wait[nWait++] = { type, a, b }; }
        void runEvents() { const int n = nWait; nWait = 0; for (int i = 0; i < n; ++i) apply (wait[i].type, wait[i].a, wait[i].b); }
        void apply (int type, float a, float b)
        {
            switch (type)
            {
                case evStrike: byHand.set ((size_t) std::clamp ((int) a, 0, 127)); noteOn (std::clamp ((int) a, 0, 127), std::clamp ((double) b, 0.02, 1.0)); break;
                case evOff:    byHand.reset ((size_t) std::clamp ((int) a, 0, 127)); noteOff ((int) a); break;
                case evGrab:   if (std::isfinite (a)) voice[shown].grab (std::clamp ((double) a, -5.0, 3.0)); break;
                case evLetGo:  voice[shown].letGo(); break;
                case evPanic:  for (auto& m : voice) m.stop(); echo.reset(); yard.reset(); pool.reset(); nHeld = 0; byHand.reset(); break;
                default: break;
            }
        }

        inline void process (double, double, double* out)
        {
            if (nWait > 0) runEvents();
            player.tick (steps, [this] (const sk::steps::Hit& h) { landIn = player.lead > 0.0 ? h.early : -1.0; if (h.slide && slideOn (h.note)) return; noteOn (h.note, 1.0 - velSens * (1.0 - h.velocity / 127.0)); landIn = -1.0; }, [this] (int n) { if (! byHand[(size_t) (n & 127)]) noteOff (n); });   // (a key held by hand is not let go by a step)
            Frame f; double pos[3] = { 0, 0, 0 };
            for (int i = 0; i < kVoices; ++i)
            {
                auto& m = voice[i];
                if (! m.isAwake()) continue;
                const Frame q = m.process (own[i]); f.mid += q.mid; f.side += q.side; f.rear += q.rear;
                if (i == shown) { for (int e = 0; e < m.nEv; ++e) trace.event (m.ev[e].kind, (float) m.ev[e].value); }
                m.nEv = 0;
                if (! m.isAwake()) pool.voiceDone (i);
            }
            gEcho += (tEcho - gEcho) * smooth; gYard += (tYard - gYard) * smooth; gWidth += (tWidth - gWidth) * smooth; gGain += (tGain - gGain) * smooth;

            double mid = f.mid, eSide = 0.0, y4[4] = { 0, 0, 0, 0 };
            if (gEcho > 1.0e-4 || echo.energy > 1.0e-10)
            {
                double a = 0.0, b = 0.0; echo.process (mid, a, b);
                mid += (a + b) * 1.5 * gEcho; eSide = (a - b) * 1.5 * gEcho;
            }
            if (gYard > 1.0e-4 || yard.energy > 1.0e-10) { yard.process (mid, y4); for (auto& q : y4) q *= 0.32 * gYard; }

            const double w = 2.0 * gWidth, side = w * (f.side + 0.6 * eSide + 0.8 * y4[1]);   // (Width 50: as it falls; the sides cancel in mono)
            double o[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
            if (format == 0) { const double m = mid + y4[0]; o[0] = m + side; o[1] = m - side; }
            else
            {
                const double m = 0.72 * mid + 0.6 * y4[0], back = (0.5 + 0.5 * gWidth) * 1.3;
                o[0] = m + side; o[1] = m - side; o[2] = 0.5 * mid;
                sub1 += (mid - sub1) * subC; sub2 += (sub1 - sub2) * subC; o[3] = sub2 * lfe;
                const double r = 0.8 * w * f.rear, e = 0.5 * eSide * w;
                if (format == 1) { o[4] = back * y4[2] + 0.7 * r - e; o[5] = back * y4[3] - 0.5 * r + e; }
                else { o[4] = back * 0.8 * y4[2] + 0.6 * r - e; o[5] = back * 0.8 * y4[3] - 0.45 * r + e; o[6] = back * 0.7 * (y4[1] + y4[3]) - 0.4 * r; o[7] = back * 0.7 * (y4[1] - y4[3]) + 0.5 * r; }
            }
            cut.process (o);
            // the preview's limiter, linked over every speaker: it catches a peak on its own sample, so nothing is delayed
            double pk = 0.0; for (auto& q : o) { q *= gGain; pk = std::max (pk, std::abs (q)); }
            env = std::max (pk, env * limC); const double red = 1.0 / std::max (1.0, env / 0.95); redHold = std::min (redHold, red);
            for (int c = 0; c < 8; ++c) out[c] = o[c] * red;

            const float wv = (float) out[0]; if (std::abs (wv) > std::abs (hopPk)) hopPk = wv;
            if (++hopN >= hop) { for (int i = 0; i < 3; ++i) pos[i] = voice[shown].position (i); trace.step (pos, hopPk); hopN = 0; hopPk = 0.0f; }
        }

        void fillView (View& v)
        {
            const auto& m = voice[shown]; v.motion = m.isAwake() ? m.motion() : 0; v.note = noteOf[shown]; v.height = (float) std::max (0.01, m.height()); v.hum = (float) m.humLevel(); v.hz = (float) m.hz();
            v.voices = 0; for (const auto& q : voice) v.voices += q.isAwake() ? 1 : 0;
            v.format = format; v.reduction = (float) redHold; redHold = 1.0; v.bpm = (float) bpm;
        }

        bool sounding() const { for (const auto& m : voice) if (m.isAwake()) return true; return echo.energy > 1.0e-10 || yard.energy > 1.0e-10; }
        // is something still to come (a weight in the air, a key held)? and: start at take k (renders)
        bool pending() const { for (int i = 0; i < kVoices; ++i) if (voice[i].isAwake() && (voice[i].motion() == held || voice[i].motion() == 4)) return true; return false; }
        void skipTakes (int k) { count = (std::uint32_t) std::max (0, k); }
        const Trace& motionTrace() const { return trace; }
        const Machine& machine (int i) const { return voice[i]; }   // (tests)
        int shownVoice() const { return shown; }

    private:
        // (a machine this heavy has no top octaves: above about F6 a key plays the same note an octave lower)
        double hzOf (int note) const { double f = 440.0 * std::pow (2.0, (note + tune + bend - 69.0) / 12.0); while (f > 1400.0) f *= 0.5; return f; }

        // what a hit was set up with stays as it was until the next hit (a weight does not change shape in the air); the rest follows the controls
        static void keepShape (Pars& mine, const Pars& now)
        {
            const Pars was = mine; mine = now;
            mine.fall = was.fall; mine.fallKind = was.fallKind; mine.beat = was.beat; mine.stack = was.stack; mine.body = was.body; mine.ground = was.ground;
        }

        std::uint32_t takeSeed()
        {
            const std::uint32_t n = takes == 1 ? 0u : takes == 2 ? count % 8u : count; ++count;
            std::uint32_t s = seed * 0x9E3779B1u + (n + 1u) * 0x85EBCA77u; s ^= s >> 15; s *= 0x2C1B3C6Du; s ^= s >> 12; return s | 1u;
        }

        // a step that slides: the machine that swings goes to the new note without a hit. (With the hoist a hit is a fall, so there it is one)
        bool slideOn (int note)
        {
            if (live.fall) return false;
            int i = 0; if (four) { i = shown; if (! voice[i].isAwake()) return false; } else if (! voice[0].isAwake() || nHeld == 0) return false;
            slid = true; for (auto& m : voice) m.setGlide (std::max (glide, kSlide)); noteOf[i] = note; voice[i].slideTo (hzOf (note));
            if (! four && nHeld < 16) heldKeys[nHeld++] = note;
            landIn = -1.0; return true;
        }

        void scattered (int i, float* w) const { std::copy (raw, raw + kNumParams, w); thrown[i].apply (w, kParams, kDials); }
        void hit (int i, int note, double vel) { const auto take = takeSeed(); if (slid) { slid = false; for (auto& m : voice) m.setGlide (glide); } own[i] = live; if (thrown[i].roll (raw, pRandom, take)) { float w[kNumParams]; scattered (i, w); own[i] = toPars (w, bpm); tEcho = w[pEcho] / 100.0; tYard = w[pYard] / 100.0; } if (landIn >= 0.0) own[i].beat = std::max (0.03, landIn); noteOf[i] = note; shown = i; voice[i].strike (own[i], hzOf (note), vel, take); }

        void noteOn (int note, double vel)
        {
            if (four)
            {
                int i = -1; for (int q = 0; q < kVoices; ++q) if (voice[q].isAwake() && noteOf[q] == note) i = q;
                if (i < 0) i = pool.noteOn (note).voice; else pool.slot[(size_t) i] = { true, true, note, 0, ++pool.clock };
                hit (i, note, vel); return;
            }
            for (int q = 1; q < kVoices; ++q) if (voice[q].isAwake()) voice[q].release();
            for (int q = 0; q < nHeld; ++q) if (heldKeys[q] == note) { for (int r = q; r + 1 < nHeld; ++r) heldKeys[r] = heldKeys[r + 1]; --nHeld; break; }
            const bool slide = glide > 0.001 && nHeld > 0 && voice[0].isAwake() && ! live.fall;
            if (nHeld < 16) heldKeys[nHeld++] = note;
            if (slide) { noteOf[0] = note; voice[0].slideTo (hzOf (note)); }
            else hit (0, note, vel);
        }
        void noteOff (int note)
        {
            for (int q = 0; q < kVoices; ++q) if (four || q > 0) if (noteOf[q] == note) voice[q].release();
            for (int q = 0; q < nHeld; ++q)
                if (heldKeys[q] == note)
                {
                    const bool top = q == nHeld - 1;
                    for (int r = q; r + 1 < nHeld; ++r) heldKeys[r] = heldKeys[r + 1];
                    --nHeld;
                    if (nHeld == 0) voice[0].release();
                    else if (top && glide > 0.001 && voice[0].isAwake()) { noteOf[0] = heldKeys[nHeld - 1]; voice[0].slideTo (hzOf (noteOf[0])); }   // back to the key still down
                    break;
                }
        }
        void allOff() { for (auto& m : voice) m.release(); nHeld = 0; byHand.reset(); porta = false; }

        Machine voice[kVoices]; Pars own[kVoices], live; int noteOf[kVoices] = { 31, 31, 31, 31 };
        sk::inst::VoicePool<kVoices> pool; int heldKeys[16] {}, nHeld = 0, shown = 0;
        SpringEcho echo; Yard yard; LowCut cut; Trace trace;
        float raw[kNumParams] {}; sk::scatter::Throw<kNumDials> thrown[kVoices];
        static constexpr int kWait = 32; struct Waiting { int type; float a, b; } wait[kWait] {}; int nWait = 0;
        mutable sk::steps::Pattern steps; sk::steps::Player player; double landIn = -1.0, fallShare = -1.0; bool slid = false, porta = false; std::bitset<128> byHand; static constexpr double kSlide = 0.07;
        double rate = 48000.0, bpm = 120.0, glide = 0.0, velSens = 0.8, tune = 0.0, bend = 0.0, lfe = 0.3;
        double tEcho = 0, tYard = 0, tWidth = 0.5, tGain = 0.8, gEcho = 0, gYard = 0, gWidth = 0.5, gGain = 0.8, smooth = 0.01, limC = 0.9997, env = 0.0, redHold = 1.0, subC = 0.01, sub1 = 0.0, sub2 = 0.0;
        int takes = 0, format = 0, hop = 32, hopN = 0; float hopPk = 0.0f; bool four = false, snap = true;
        std::uint32_t seed = 0x9e3779b9u, count = 0;
    };
}
