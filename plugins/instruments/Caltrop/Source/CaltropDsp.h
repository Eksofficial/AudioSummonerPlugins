#pragma once

// Caltrop's kit engine: the machine behind the Summoner Kit's Dsp contract.
//  - One machine, as a hat or a snare is one instrument: every key strikes the same drum or plate at the sample it falls on, with no
//    latency, and whatever is still ringing goes on ringing or is choked by the lid. See padOf (CaltropParams.h) for the keys.
//  - The mod wheel opens the lid and a foot pedal (CC 4) shuts it, while it rings.
//  - The strike stays in the middle. Width spreads the rattle, the high ringing of the plates and the yard. On a 5.1 or 7.1 track the
//    hit sits across the front with some of it in the centre, the rattle and the yard come from all round, and the LFE Send feeds the sub.
//  - The step sequencer (SkSteps.h) plays the pad of its key; a step marked with a ring plays the lid the other way (openOf), as an open hat
//    between shut ones. It comes before the machine in process(), so a step and a MIDI note sound alike.
//  - The window reads the machine from Trace, without locks.

#include <atomic>
#include <vector>
#include "SkInstrument.h"
#include "SkSpatial.h"
#include "SkSteps.h"
#include "CaltropMachine.h"
#include "CaltropParams.h"

namespace clt
{
    // What the window shows: where everything is now, the hits as they land, and the last few milliseconds of sound for the coals.
    // (single numbers, each written whole by the audio thread)
    struct Trace
    {
        static constexpr int kSound = 8192, kEvents = 64, kThings = 16;
        std::atomic<float> lid { 1.0f }, struck { 0.0f }, rattle { 0.0f }, shaking { 0.0f }, thing[kThings] {}, sound[kSound] {};
        std::atomic<std::uint32_t> at { 0 }, evAt { 0 };
        std::atomic<int> evKind[kEvents] {}, evStick[kEvents] {}; std::atomic<float> evValue[kEvents] {};
        void hear (float w) { const auto i = at.load (std::memory_order_relaxed); sound[i % kSound].store (w, std::memory_order_relaxed); at.store (i + 1, std::memory_order_release); }
        void event (int kind, float value, int stick)
        {
            const auto i = evAt.load (std::memory_order_relaxed); const auto q = i % kEvents;
            evKind[q].store (kind, std::memory_order_relaxed); evStick[q].store (stick, std::memory_order_relaxed); evValue[q].store (value, std::memory_order_relaxed);
            evAt.store (i + 1, std::memory_order_release);
        }
    };

    class Dsp
    {
    public:
        // events from the window (SkProcessor::postEvent): evStrike (pad, velocity 0..1, 1 = one stick only), evOff, evLid (how high), evLidGo, evPanic
        enum Event { evStrike = 1, evOff, evLid, evLidGo, evPanic };
        struct View { int pad = 2, awake = 0, rolling = 0, format = 0; float reduction = 1.0f, bpm = 120.0f, tune = 0.0f; };

        Dsp() = default;
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine with `dsp = pristine`: silence and the clean copy's takes; nothing is allocated
        Dsp& operator= (const Dsp& o) { if (this != &o) { seed = o.seed; reset(); } return *this; }

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0; machine_.prepare (rate); yard.prepare (rate); hex.prepare (rate); player.prepare (rate);
            smooth = 1.0 - std::exp (-1.0 / (0.008 * rate)); limC = std::pow (0.9997, 48000.0 / rate); subC = 1.0 - std::exp (-kTau * 90.0 / rate); hop = std::max (1, (int) std::lround (rate / 500.0));
            reset();
        }
        void reset()
        {
            machine_.reset(); yard.reset(); hex.reset(); player.reset(); env = 0.0; sub1 = sub2 = 0.0; hopN = 0; count = 0; snap = true; bend = keyTune = 0.0; redHold = 1.0; lastNote = -1; nHands = 0;
        }
        void regenerate (unsigned int s) { seed = s ? s : 0x9e3779b9u; count = 0; }
        void setOutput (sk::OutMode m, double lfeSend) { format = m == sk::OutMode::surround71 ? 2 : m == sk::OutMode::surround51 ? 1 : 0; lfe = std::clamp (lfeSend, 0.0, 1.0); machine_.setWidth (format == 0 ? 1 : 2); }
        void setTransport (double b, double ppq, bool playing) { if (b > 1.0 && std::isfinite (b)) bpm = b; player.begin (steps, bpm, ppq, playing); }
        // the step sequencer's pattern: the window writes it, it is saved with the session and presets leave it alone
        sk::steps::Pattern& pattern() const { return steps; }
        std::string saveExtra() const { return steps.save(); }
        bool loadExtra (const std::string& s) { steps.load (s); return true; }
        void command (int) {}
        int getLatencySamples() const { return 0; }

        void setParams (const float* v)
        {
            live = toPars (v, bpm); tune = live.tune; send();
            velSens = v[pVelocity] / 100.0; takes = (int) (v[pTakes] + 0.5f);
            tYard = v[pYard] / 100.0; tWidth = v[pWidth] / 100.0; tGain = 0.9 * std::pow (10.0, v[pVolume] / 20.0); yard.setLength (v[pYardTime]);
            hex.set ((int) (v[pHexKind] + 0.5f), v[pHex] / 100.0, v[pCut], v[pReso] / 100.0);
            if (snap) { hex.reset(); gYard = tYard; gWidth = tWidth; gGain = tGain; snap = false; }
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            switch (type)
            {
                case 1: if (d2 > 0) { const auto k = padOf (d1); keyTune = k.tune; lastNote = d1; hit (k.how, 1.0 - velSens * (1.0 - d2 / 127.0), false); break; } [[fallthrough]];
                case 2: if (d1 == lastNote) { machine_.release(); lastNote = -1; } break;
                case 3: machine_.release(); lastNote = -1; break;
                case 4: if (d1 == 1 || d1 == 4) { const double u = d1 == 1 ? d2 / 127.0 : 1.0 - d2 / 127.0; machine_.lidTo (-0.9 + u * (1.15 + 1.9 * live.gap)); } break;
                case 5: bend = (d1 - 8192) / 8192.0 * 2.0; send(); break;
                default: break;
            }
        }
        void event (int type, float a, float b, float c)
        {
            switch (type)
            {
                case evStrike: case evOff: if (nHands < 16) hands[nHands++] = { type == evStrike, std::clamp ((int) a, 0, (int) asItIs), std::isfinite (b) ? std::clamp ((double) b, 0.02, 1.0) : 1.0, c > 0.5f }; break;   // (played with the next sample: the block's own settings come after its events)
                case evLid:    if (std::isfinite (a)) machine_.lidTo (a); break;
                case evLidGo:  machine_.letLidGo(); break;
                case evPanic:  machine_.reset(); send(); yard.reset(); hex.reset(); break;
                default: break;
            }
        }

        inline void process (double, double, double* out)
        {
            if (nHands > 0)
            {
                for (int i = 0; i < nHands; ++i) { const auto& q = hands[i]; if (q.strike) { keyTune = 0.0; lastNote = -1; hit (q.pad, q.vel, q.single); } else machine_.release(); }
                nHands = 0;
            }
            player.tick (steps, [this] (const sk::steps::Hit& h) { const auto q = padOf (h.note); keyTune = q.tune; lastNote = h.note; hit (h.mark ? otherLid (q.how) : q.how, 1.0 - velSens * (1.0 - h.velocity / 127.0), false); }, [this] (int n) { midiEvent (2, 1, n, 0); });
            Frame f = machine_.process();
            for (int e = 0; e < machine_.nEv; ++e) trace.event (machine_.ev[e].kind, (float) machine_.ev[e].value, machine_.ev[e].stick);
            machine_.nEv = 0;
            if (! hex.idle()) { double q[3] = { f.mid, f.side, f.rear }; hex.process (q, format == 0 ? 2 : 3); f.mid = q[0]; f.side = q[1]; f.rear = q[2]; }
            gYard += (tYard - gYard) * smooth; gWidth += (tWidth - gWidth) * smooth; gGain += (tGain - gGain) * smooth;

            double y4[4] = { 0, 0, 0, 0 };
            if (gYard > 1.0e-4 || yard.energy > 1.0e-10) { yard.process (f.mid, y4); for (auto& q : y4) q *= gYard; }
            const double w = 2.0 * gWidth, mid = f.mid, side = w * (0.5 * f.side + 0.6 * y4[1]);     // (Width 50: as it falls; the sides cancel in mono)
            double o[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
            if (format == 0) { const double m = mid + y4[0]; o[0] = m + side; o[1] = m - side; }
            else
            {
                const double m = 0.72 * mid + 0.6 * y4[0], back = (0.5 + 0.5 * gWidth) * 1.3, r = 0.55 * w * f.rear;
                o[0] = m + side; o[1] = m - side; o[2] = 0.5 * mid;
                sub1 += (mid - sub1) * subC; sub2 += (sub1 - sub2) * subC; o[3] = sub2 * lfe;
                if (format == 1) { o[4] = back * y4[2] + r; o[5] = back * y4[3] - 0.8 * r; }
                else { o[4] = back * 0.8 * y4[2] + 0.8 * r; o[5] = back * 0.8 * y4[3] - 0.7 * r; o[6] = back * 0.7 * (y4[1] + y4[3]) - 0.6 * r; o[7] = back * 0.7 * (y4[1] - y4[3]) + 0.7 * r; }
            }
            // the preview's limiter, linked over every speaker: it catches a peak on its own sample, so nothing is delayed
            double pk = 0.0; for (auto& q : o) { q *= gGain; pk = std::max (pk, std::abs (q)); }
            env = std::max (pk, env * limC); const double red = 1.0 / std::max (1.0, env / 0.95); redHold = std::min (redHold, red);
            for (int c = 0; c < 8; ++c) out[c] = o[c] * red;

            trace.hear ((float) (0.5 * (out[0] + out[1])));
            if (++hopN >= hop)
            {
                hopN = 0; const auto rl = std::memory_order_relaxed; trace.lid.store ((float) machine_.lid(), rl); trace.struck.store (machine_.isAwake() ? (float) machine_.struck() : 0.0f, rl); trace.rattle.store (machine_.isAwake() ? (float) machine_.rattle() : 0.0f, rl);
                trace.shaking.store ((float) machine_.shaking(), rl); for (int i = 0; i < Trace::kThings; ++i) trace.thing[i].store ((float) machine_.height (i), rl);
            }
        }

        void fillView (View& v)
        {
            v.pad = machine_.pad(); v.awake = machine_.isAwake() ? 1 : 0; v.rolling = machine_.rolling() || machine_.shaking() != 0.0 ? 1 : 0;
            v.format = format; v.reduction = (float) redHold; redHold = 1.0; v.bpm = (float) bpm; v.tune = (float) (tune + keyTune + bend);
        }

        bool sounding() const { return nHands > 0 || machine_.isAwake() || hex.ringing() || yard.energy > 1.0e-10; }
        bool pending() const { return nHands > 0 || machine_.pending(); }        // is a hit still to come?
        void skipTakes (int k) { count = (std::uint32_t) std::max (0, k); }
        const Trace& motionTrace() const { return trace; }
        const Machine& machine() const { return machine_; }        // (tests)

    private:
        void send() { Pars p = live; p.tune = std::clamp (tune + keyTune + bend, -48.0, 48.0); machine_.setPars (p); }
        std::uint32_t takeSeed()
        {
            const std::uint32_t n = takes == 1 ? 0u : takes == 2 ? count % 8u : count; ++count;
            std::uint32_t s = seed * 0x9E3779B1u + (n + 1u) * 0x85EBCA77u; s ^= s >> 15; s *= 0x2C1B3C6Du; s ^= s >> 12; return s | 1u;
        }
        void hit (int how, double vel, bool single) { send(); machine_.reseed (takeSeed()); if (takes != 0) machine_.settle(); machine_.play (how, std::clamp (vel, 0.02, 1.0), single); }

        struct Hand { bool strike; int pad; double vel; bool single; } hands[16] {}; int nHands = 0;   // what the window did since the last block
        Machine machine_; Pars live; Yard yard; Hex hex; Trace trace; mutable sk::steps::Pattern steps; sk::steps::Player player;
        double rate = 48000.0, bpm = 120.0, velSens = 0.8, tune = 0.0, keyTune = 0.0, bend = 0.0, lfe = 0.3;
        double tYard = 0, tWidth = 0.5, tGain = 0.9, gYard = 0, gWidth = 0.5, gGain = 0.9, smooth = 0.01, limC = 0.9997, env = 0.0, redHold = 1.0, subC = 0.01, sub1 = 0.0, sub2 = 0.0;
        int takes = 0, format = 0, hop = 96, hopN = 0, lastNote = -1; bool snap = true; std::uint32_t seed = 0x9e3779b9u, count = 0;
    };
}
