#pragma once

// Testudo's kit engine: the machine behind the Summoner Kit's Dsp contract.
//  - One wall, five shields: every key strikes a shield at the sample it falls on, with no latency (see keyOf in TestudoParams.h).
//  - The mod wheel pulls the roof down, and so does a foot pedal (CC 4). The roof cuts off everything that rings, the yard too.
//  - On a 5.1 or 7.1 track the wall stands across the front with some of it in the centre, the yard and what the walls scatter come
//    from all round, and the LFE Send feeds the sub.
//  - The step sequencer (SkSteps.h) plays a shield on each step; a marked step drops the roof, with a hit or by itself. It comes before
//    the machine in process(), so a step and a MIDI note sound alike.
//  - The window reads the machine from Trace, without locks.

#include <atomic>
#include <vector>
#include "SkInstrument.h"
#include "SkSpatial.h"
#include "SkSteps.h"
#include "TestudoMachine.h"
#include "TestudoParams.h"

namespace tst
{
    // What the window shows: how loud each shield is, where the roof is, and the hands as they land.
    // (single numbers, each written whole by the audio thread)
    struct Trace
    {
        static constexpr int kEvents = 128;
        std::atomic<float> env[kShields] {}, roof { 1.0f }, wet { 0.0f }; std::atomic<std::uint32_t> evAt { 0 };
        std::atomic<int> evKind[kEvents] {}, evShield[kEvents] {}, evHand[kEvents] {}; std::atomic<float> evValue[kEvents] {};
        void event (const Machine::Ev& e)
        {
            const auto i = evAt.load (std::memory_order_relaxed), q = i % kEvents; const auto rl = std::memory_order_relaxed;
            evKind[q].store (e.kind, rl); evShield[q].store (e.shield, rl); evHand[q].store (e.hand, rl); evValue[q].store ((float) e.value, rl); evAt.store (i + 1, std::memory_order_release);
        }
    };

    class Dsp
    {
    public:
        // events from the window (SkProcessor::postEvent): evStrike (shield, velocity 0..1, 1 = one hand only), evDrop, evHold (how open), evLetGo, evPanic
        enum Event { evStrike = 1, evDrop, evHold, evLetGo, evPanic };
        struct View { int shield = 0, awake = 0, format = 0; float reduction = 1.0f, bpm = 120.0f; };

        Dsp() { preparePattern (steps); }
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine with `dsp = pristine`: silence and the clean copy's takes; nothing is allocated
        Dsp& operator= (const Dsp& o) { if (this != &o) { seed = o.seed; reset(); } return *this; }

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0; machine_.prepare (rate); player.prepare (rate);
            smooth = 1.0 - std::exp (-1.0 / (0.008 * rate)); limC = std::pow (0.9997, 48000.0 / rate); subC = 1.0 - std::exp (-kTau * 90.0 / rate); hop = std::max (1, (int) std::lround (rate / 500.0));
            reset();
        }
        void reset()
        {
            machine_.reset(); player.reset(); env = sub1 = sub2 = 0.0; hopN = 0; for (auto& c : count) c = 0; snap = true; bend = 0.0; for (auto& k : keyTune) k = 0.0; redHold = 1.0; heldKey = -1; nHands = 0;
        }
        void regenerate (unsigned int s) { seed = s ? s : 0x9e3779b9u; for (auto& c : count) c = 0; }
        void setOutput (sk::OutMode m, double lfeSend) { format = m == sk::OutMode::surround71 ? 2 : m == sk::OutMode::surround51 ? 1 : 0; lfe = std::clamp (lfeSend, 0.0, 1.0); machine_.setSurround (format != 0); }
        void setTransport (double b, double ppq, bool playing) { if (b > 1.0 && std::isfinite (b)) bpm = b; player.begin (steps, bpm, ppq, playing); }
        // the step sequencer's pattern: the window writes it, it is saved with the session and presets leave it alone
        sk::steps::Pattern& pattern() const { return steps; }
        std::string saveExtra() const { return steps.save(); }
        bool loadExtra (const std::string& s) { steps.load (s); return true; }
        void command (int) {}
        int getLatencySamples() const { return 0; }

        void setParams (const float* v)
        {
            live = toPars (v); send(); velSens = v[pVelocity] / 100.0; takes = (int) std::lround (v[pTakes]); tGain = 0.9 * std::pow (10.0, v[pVolume] / 20.0); if (snap) { gGain = tGain; snap = false; }
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            switch (type)
            {
                case 1:
                    if (d2 > 0)
                    {
                        const auto k = keyOf (d1);
                        if (k.kind == keyRoofFalls) machine_.drop(); else if (k.kind == keyRoofHeld) { heldKey = d1; machine_.hold (0.0); }
                        else { keyTune[k.shield] = k.tune; hit (k.shield, 1.0 - velSens * (1.0 - d2 / 127.0), k.kind == keyOneHand); }
                        break;
                    }
                    [[fallthrough]];
                case 2: if (d1 == heldKey) { heldKey = -1; machine_.letGo(); } break;
                case 3: if (heldKey >= 0) { heldKey = -1; machine_.letGo(); } break;
                case 4: if (d1 == 1 || d1 == 4) { if (d2 > 0) machine_.hold (1.0 - d2 / 127.0); else machine_.letGo(); } break;
                case 5: bend = (d1 - 8192) / 8192.0 * 2.0; send(); break;
                default: break;
            }
        }
        void event (int type, float a, float b, float c)
        {
            switch (type)
            {
                case evStrike: if (nHands < 16) hands[nHands++] = { std::clamp ((int) a, 0, kShields - 1), std::isfinite (b) ? std::clamp ((double) b, 0.02, 1.0) : 1.0, c > 0.5f }; break;   // (played with the next sample: the block's own settings come after its events)
                case evDrop:   machine_.drop(); break;
                case evHold:   if (std::isfinite (a)) machine_.hold (a); break;
                case evLetGo:  machine_.letGo(); break;
                case evPanic:  machine_.reset(); send(); break;
                default: break;
            }
        }

        inline void process (double, double, double* out)
        {
            if (nHands > 0) { for (int i = 0; i < nHands; ++i) { const auto q = hands[i]; keyTune[q.shield] = 0.0; hit (q.shield, q.vel, q.one); } nHands = 0; }
            player.tick (steps, [this] (const sk::steps::Hit& h) { step (h); }, [] (int) {});
            const Frame f = machine_.process();
            for (int e = 0; e < machine_.nEv; ++e) trace.event (machine_.ev[e]);
            machine_.nEv = 0; gGain += (tGain - gGain) * smooth;

            double o[8] = { f.l, f.r, 0, 0, 0, 0, 0, 0 };
            if (format != 0)
            {
                const double mid = 0.5 * (f.l + f.r); o[0] = 0.9 * f.l - 0.15 * mid; o[1] = 0.9 * f.r - 0.15 * mid; o[2] = 0.45 * mid; sub1 += (mid - sub1) * subC; sub2 += (sub1 - sub2) * subC; o[3] = sub2 * lfe;
                if (format == 1) { o[4] = 0.8 * (f.back[0] + 0.5 * f.back[2]); o[5] = 0.8 * (f.back[1] + 0.5 * f.back[3]); }
                else { o[4] = 0.8 * f.back[0]; o[5] = 0.8 * f.back[1]; o[6] = 0.75 * f.back[2]; o[7] = 0.75 * f.back[3]; }
            }
            // the preview's limiter, linked over every speaker: it catches a peak on its own sample, so nothing is delayed
            double pk = 0.0; for (auto& q : o) { q *= gGain; pk = std::max (pk, std::abs (q)); }
            env = std::max (pk, env * limC); const double red = 1.0 / std::max (1.0, env / 0.95); redHold = std::min (redHold, red);
            for (int c = 0; c < 8; ++c) out[c] = o[c] * red;

            if (++hopN >= hop)
            {
                hopN = 0; const auto rl = std::memory_order_relaxed; const bool on = machine_.isAwake(); trace.roof.store ((float) machine_.roofNow(), rl); trace.wet.store (on ? (float) machine_.wetNow() : 0.0f, rl);
                for (int i = 0; i < kShields; ++i) trace.env[i].store (on ? (float) machine_.envOf (i) : 0.0f, rl);
            }
        }

        void fillView (View& v) { v.shield = lastShield; v.awake = machine_.isAwake() ? 1 : 0; v.format = format; v.reduction = (float) redHold; redHold = 1.0; v.bpm = (float) bpm; }

        bool sounding() const { return nHands > 0 || machine_.isAwake(); }
        bool pending() const { return nHands > 0 || machine_.pending(); }        // is a hand still to come?
        void skipTakes (int k) { for (auto& c : count) c = (std::uint32_t) std::max (0, k); }
        const Trace& motionTrace() const { return trace; }
        const Machine& machine() const { return machine_; }        // (tests)

    private:
        void send() { Pars p = live; for (int i = 0; i < kShields; ++i) p.s[i].tune = std::clamp (p.s[i].tune + keyTune[i] + bend, -48.0, 48.0); machine_.setPars (p); }
        std::uint32_t takeSeed (int shield)
        {
            auto& c = count[shield]; const std::uint32_t n = takes == 1 ? 0u : takes == 2 ? c % 8u : c; ++c;
            std::uint32_t s = (seed + (std::uint32_t) shield * 0x632BE5ABu) * 0x9E3779B1u + (n + 1u) * 0x85EBCA77u; s ^= s >> 15; s *= 0x2C1B3C6Du; s ^= s >> 12; return s | 1u;
        }
        void hit (int shield, double vel, bool one) { lastShield = shield; send(); machine_.reseed (shield, takeSeed (shield)); if (takes != 0) machine_.settle (shield); machine_.strike (shield, std::clamp (vel, 0.02, 1.0), one); }
        // a step: the roof falls first, then the hand lands and opens it again. With nothing else to shut it, it falls once more just after the hit
        void step (const sk::steps::Hit& h)
        {
            if (h.mark) machine_.drop();
            if (h.on) { const auto k = keyOf (h.note); keyTune[k.shield] = 0.0; hit (k.shield, 1.0 - velSens * (1.0 - h.velocity / 127.0), false); if (h.mark && shutSec (live.shut) <= 0.0) machine_.drop (0.11); }
        }

        struct Hand { int shield; double vel; bool one; } hands[16] {}; int nHands = 0;   // what the window did since the last block
        Machine machine_; Pars live; Trace trace; mutable sk::steps::Pattern steps; sk::steps::Player player;
        double rate = 48000.0, bpm = 120.0, velSens = 0.8, bend = 0.0, lfe = 0.3, keyTune[kShields] {};
        double tGain = 0.9, gGain = 0.9, smooth = 0.01, limC = 0.9997, env = 0.0, redHold = 1.0, subC = 0.01, sub1 = 0.0, sub2 = 0.0;
        int takes = 0, format = 0, hop = 96, hopN = 0, heldKey = -1, lastShield = 0; bool snap = true; std::uint32_t seed = 0x9e3779b9u, count[kShields] {};
    };
}
