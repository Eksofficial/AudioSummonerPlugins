#pragma once

// Springald's kit engine: the machine behind the Summoner Kit's Dsp contract.
//  - MIDI notes shoot at the sample they fall on, with no latency. Up to four notes together; with Glide one, sliding from the last. A key
//    let go only matters when Range is all the way up (the bolt flies as long as the key is down); the sustain pedal holds those too.
//  - Velocity, pitch bend (two semitones) and the mod wheel (opens Bright) are read; the step sequencer calls the same noteOn and noteOff
//  - On a 5.1 or 7.1 track the shot stands across the front with some of it in the centre, a wide chord reaches round to the sides, the
//    yard comes from all round, and the kit's LFE Send feeds the sub
//  - The window reads the shots and the landings from Trace (a lock-free ring) and the strings' movement from the View

#include <atomic>
#include <bitset>
#include <mutex>
#include <string>
#include "SkInstrument.h"
#include "SkSpatial.h"
#include "SkSteps.h"
#include "SpringaldParams.h"

namespace spr
{
    // the shots and landings, written by the audio thread and read by the window; every value is written whole
    struct Trace
    {
        static constexpr int kEvents = 64;
        std::atomic<std::uint32_t> at { 0 }; std::atomic<int> kind[kEvents] {}, note[kEvents] {}, step[kEvents] {}; std::atomic<float> vel[kEvents] {}, flight[kEvents] {};
        void add (const Event& e) { const auto i = at.load (std::memory_order_relaxed); const auto q = i % kEvents; kind[q].store (e.kind, std::memory_order_relaxed); note[q].store (e.note, std::memory_order_relaxed); step[q].store (e.step, std::memory_order_relaxed); vel[q].store ((float) e.vel, std::memory_order_relaxed); flight[q].store ((float) e.flight, std::memory_order_relaxed); at.store (i + 1, std::memory_order_release); }
    };

    class Dsp
    {
    public:
        // events from the window (SkProcessor::postEvent): evShoot (note, velocity 0..1, step or -1), evOff (note), evPanic
        enum Event { evShoot = 1, evOff, evPanic };
        struct View { float string[kStrings] {}, sweep = 0.0f, bpm = 120.0f, reduction = 1.0f; int voices = 0, format = 0; };

        Dsp() { steps.tuned = true; steps.note.store (presetTune (0).key); steps.scale.store (presetTune (0).scale); }
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine with `dsp = pristine`: silence and the clean copy's takes; nothing is allocated
        Dsp& operator= (const Dsp& o) { if (this != &o) { reset(); seed = o.seed; count = 0; } return *this; }

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0; machine.prepare (rate); player.prepare (rate);
            ease = 1.0 - std::exp (-kCtl / (0.008 * rate)); limC = std::pow (0.9997, 48000.0 / rate); subC = 1.0 - std::exp (-kTau * 90.0 / rate);
            reset();
        }
        void reset() { machine.reset(); player.reset(); held.reset(); pedalled.reset(); nHeld = nHands = 0; pedal = false; env = sub1 = sub2 = 0.0; redHold = 1.0; count = 0; snap = true; porta = false; bend = wheel = 0.0; hop = 0; thrown.clear(); yardBy = 0.0; }
        void regenerate (unsigned int s) { seed = s ? s : 0x9e3779b9u; count = 0; }
        void setOutput (sk::OutMode m, double lfeSend) { format = m == sk::OutMode::surround71 ? 2 : m == sk::OutMode::surround51 ? 1 : 0; lfe = std::clamp (lfeSend, 0.0, 1.0); }
        void setTransport (double b, double ppq, bool playing) { if (b > 1.0 && std::isfinite (b)) bpm = b; player.begin (steps, bpm, ppq, playing); }
        // the pattern (SkSteps.h, a note for each step): the window writes it, it is saved with the session and presets bring their own (Traits presetPattern)
        sk::steps::Pattern& pattern() const { return steps; }
        std::string saveExtra() const { auto s = steps.save(); std::lock_guard<std::mutex> g (ownLock); if (! ownText.empty()) s += ";own1;" + ownText; return s; }
        bool loadExtra (const std::string& s) { const auto at = s.find (";own1;"); steps.load (at == std::string::npos ? s : s.substr (0, at)); setOwn (OwnWaves::parse (at == std::string::npos ? std::string() : s.substr (at + 6))); return true; }
        // the player's own wavetable (never from the audio thread, and one caller at a time): built beside the one that sounds, then swapped in. Empty takes it out
        void setOwn (const OwnWaves::Cycles& c) const
        {
            std::lock_guard<std::mutex> g (ownLock);      // (only the text: the audio thread never takes it)
            if (c.empty()) { ownText.clear(); ownAt.store (-1, std::memory_order_release); return; }
            const int to = ownAt.load() == 0 ? 1 : 0; ownText = OwnWaves::text (c); ownSet[to].build (OwnWaves::spectrum (c)); ownAt.store (to, std::memory_order_release);
        }
        OwnWaves::Cycles ownCycles() const { std::lock_guard<std::mutex> g (ownLock); return OwnWaves::parse (ownText); }
        bool hasOwn() const { return ownAt.load (std::memory_order_acquire) >= 0; }
        void command (int) {}
        int getLatencySamples() const { return 0; }

        void setParams (const float* v)
        {
            std::copy (v, v + kNumParams, raw); const int kind = want.kind; want = toPars (v); velSens = v[pVelocity] / 100.0; takes = (int) (v[pTakes] + 0.5f); tune = v[pTune]; tGain = 0.85 * std::pow (10.0, v[pVolume] / 20.0);
            if (want.kind != kind && ! snap) machine.changedKind();
            if (snap) { pickOwn(); now = want; now.bend = std::pow (2.0, (bend + tune) / 12.0); now.bright = std::min (1.0, want.bright + 0.4 * wheel); gGain = tGain; snap = false; }
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            switch (type)
            {
                case 1:
                    if (d2 > 0)
                    {   // portamento on (CC 65): a key over a held one slides to it, as a sliding step does
                        if (porta && nHeld > 0 && keys[nHeld - 1] != d1 && machine.slideFrom (keys[nHeld - 1], d1)) { held.set ((size_t) d1); for (int q = 0; q < nHeld; ++q) if (keys[q] == d1) { drop (q); break; } if (nHeld < 16) keys[nHeld++] = d1; break; }
                        noteOn (d1, 1.0 - velSens * (1.0 - d2 / 127.0)); break;
                    }
                    [[fallthrough]];
                case 2: noteOff (d1); break;
                case 3: allOff(); break;
                case 4:
                    if (d1 == 1) wheel = d2 / 127.0;
                    if (d1 == 65) porta = d2 >= 64;
                    if (d1 == 64) { const bool on = d2 >= 64; if (pedal && ! on) { pedal = false; for (int n = 0; n < 128; ++n) if (pedalled[(size_t) n]) { pedalled.reset ((size_t) n); if (! held[(size_t) n]) letGo (n); } } else pedal = on; }
                    break;
                case 5: bend = (d1 - 8192) / 8192.0 * 2.0; break;
                default: break;
            }
        }
        void event (int type, float a, float b, float c)
        {
            switch (type)
            {
                case evShoot: if (std::isfinite (a) && std::isfinite (b) && nHands < 16) hands[nHands++] = { std::clamp ((int) a, 0, 127), (int) c, std::clamp ((double) b, 0.02, 1.0) }; break;
                case evOff:   if (nHands < 16) hands[nHands++] = { std::clamp ((int) a, 0, 127), -1, 0.0 }; break;
                case evPanic: machine.stop(); held.reset(); pedalled.reset(); nHeld = 0; break;
                default: break;
            }
        }

        inline void process (double, double, double* out)
        {
            // (the window's shots wait for this block's settings: a button changes one, then shoots)
            if (nHands > 0) { for (int i = 0; i < nHands; ++i) { if (hands[i].vel > 0.0) noteOn (hands[i].note, hands[i].vel, hands[i].step); else noteOff (hands[i].note); } nHands = 0; }
            player.tick (steps, [this] (const sk::steps::Hit& h) 
            {
                const int was = stepNote; stepNote = h.note; if (h.slide && machine.slideFrom (was, h.note)) return;
                noteOn (h.note, h.mark ? 1.0 : 1.0 - velSens * (1.0 - h.velocity / 127.0), h.step, h.mark);
            }, [this] (int n) { if (! held[(size_t) n]) noteOff (n); });      // (a key held by hand is not let go by a step)
            if (++hop >= kCtl) { hop = 0; control(); }
            double l = 0.0, r = 0.0, y[4] = { 0, 0, 0, 0 }; machine.process (now, l, r, y);
            for (int i = 0; i < machine.nEv; ++i) trace.add (machine.ev[i]);
            machine.nEv = 0;
            double o[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
            if (format == 0) { o[0] = l + y[0]; o[1] = r + y[1]; }
            else
            {
                const double mid = 0.5 * (l + r), side = 0.5 * (l - r), m = 0.78 * mid;
                o[0] = m + side + 0.8 * y[0]; o[1] = m - side + 0.8 * y[1]; o[2] = 0.45 * mid;
                sub1 += (mid - sub1) * subC; sub2 += (sub1 - sub2) * subC; o[3] = sub2 * lfe;
                if (format == 1) { o[4] = 0.7 * side + 0.9 * y[2]; o[5] = -0.7 * side + 0.9 * y[3]; }
                else { o[4] = 0.7 * side + 0.7 * y[2]; o[5] = -0.7 * side + 0.7 * y[3]; o[6] = 0.25 * side + 0.5 * (y[2] + y[1]); o[7] = -0.25 * side + 0.5 * (y[3] + y[0]); }
            }
            // a limiter linked over every speaker: it catches a peak on its own sample, so nothing is delayed
            gGain += (tGain - gGain) * ease * (1.0 / kCtl);
            double pk = 0.0; for (auto& q : o) { q *= gGain; pk = std::max (pk, std::abs (q)); }
            env = std::max (pk, env * limC); const double red = 1.0 / std::max (1.0, env / 0.95); redHold = std::min (redHold, red);
            for (int c = 0; c < 8; ++c) out[c] = o[c] * red;
        }

        void fillView (View& v)
        {
            for (int i = 0; i < kStrings; ++i) v.string[i] = (float) machine.shown[i];
            v.sweep = (float) machine.sweep; v.voices = machine.count(); v.format = format; v.bpm = (float) bpm; v.reduction = (float) redHold; redHold = 1.0;
        }
        bool sounding() const { return machine.awake(); }
        // is something still to come (a bolt that has yet to land, a key held)? and: start at take k (renders)
        bool pending() const { return machine.inFlight (want.lands != never); }
        void skipTakes (int k) { count = (std::uint32_t) std::max (0, k); }
        const Trace& shots() const { return trace; }
        const Machine& engine() const { return machine; }   // (tests)

    private:
        // what is heard while it is turned follows the controls in steps of 16 samples; what a shot is set up with is read when it is shot
        void pickOwn() { const int i = ownAt.load (std::memory_order_acquire); machine.own = i >= 0 ? &ownSet[i] : nullptr; }
        void control()
        {
            pickOwn();
            const Pars was = now; now = want; auto go = [this] (double& to, double from, double target) { to = std::abs (target - from) < 1.0e-6 ? target : from + (target - from) * ease; };
            go (now.buzz, was.buzz, want.buzz); go (now.twist, was.twist, want.twist); go (now.bite, was.bite, want.bite); go (now.swoop, was.swoop, want.swoop); go (now.drive, was.drive, want.drive);
            go (now.yard, was.yard, std::clamp (want.yard + yardBy, 0.0, 1.0)); go (now.wide, was.wide, want.wide); go (now.sub, was.sub, want.sub); go (now.hit, was.hit, want.hit);
            go (now.bright, was.bright, std::min (1.0, want.bright + 0.4 * wheel)); go (now.bend, was.bend, std::pow (2.0, (bend + tune) / 12.0));
        }

        std::uint32_t takeSeed() { const std::uint32_t n = takes == 1 ? 0u : takes == 2 ? count % 8u : count; ++count; return seedOf (seed, n); }

        void noteOn (int note, double vel, int step = -1, bool accent = false)
        {
            if (step < 0) { held.set ((size_t) note); for (int q = 0; q < nHeld; ++q) if (keys[q] == note) { drop (q); break; } if (nHeld < 16) keys[nHeld++] = note; }
            const auto take = takeSeed(); yardBy = 0.0; const bool rnd = thrown.roll (raw, pRandom, take); if (! accent && ! rnd) { machine.shoot (now, note, vel, take, step); return; }
            Pars p = now;
            if (rnd)
            {
                float w[kNumParams]; std::copy (raw, raw + kNumParams, w); thrown.apply (w, kParams, kDials); const Pars q = toPars (w); p.draw = q.draw; p.spot = q.spot; p.range = q.range; p.thrown = true; yardBy = q.yard - want.yard;
                const double d[6] = { q.buzz - want.buzz, q.twist - want.twist, q.bright - want.bright, q.bite - want.bite, q.swoop - want.swoop, q.drive - want.drive }; for (int i = 0; i < 6; ++i) p.by[i] = d[i];
            }
            if (accent) { p.draw = std::min (1.0, p.draw + 0.3); p.knock = std::min (1.0, p.knock + 0.2); } machine.shoot (p, note, vel, take, step);      // an accent: pulled further back, at full strength
        }
        void noteOff (int note)
        {
            held.reset ((size_t) note); bool top = false; for (int q = 0; q < nHeld; ++q) if (keys[q] == note) { top = q == nHeld - 1; drop (q); break; }
            if (pedal) { pedalled.set ((size_t) note); return; }
            if (top && nHeld > 0 && want.glide > 0.0 && want.range > kHeld) { machine.slideTo (now, keys[nHeld - 1]); return; }   // back to the key still down
            letGo (note);
        }
        void letGo (int note) { machine.release (note); }
        void drop (int q) { for (int r = q; r + 1 < nHeld; ++r) keys[r] = keys[r + 1]; --nHeld; }
        void allOff() { machine.release(); held.reset(); pedalled.reset(); nHeld = 0; pedal = porta = false; }

        mutable WaveSet ownSet[2]; mutable std::atomic<int> ownAt { -1 }; mutable std::string ownText; mutable std::mutex ownLock;
        Machine machine; Pars want, now; Trace trace; mutable sk::steps::Pattern steps; sk::steps::Player player; std::bitset<128> held, pedalled; int keys[16] {}, nHeld = 0, nHands = 0, stepNote = 36; float raw[kNumParams] {}; sk::scatter::Throw<kNumDials> thrown; double yardBy = 0.0;
        struct Hand { int note, step; double vel; }; Hand hands[16] {};
        double rate = 48000.0, bpm = 120.0, velSens = 0.8, tune = 0.0, bend = 0.0, wheel = 0.0, lfe = 0.3, tGain = 0.85, gGain = 0.85, ease = 0.04, limC = 0.9997, subC = 0.01, sub1 = 0.0, sub2 = 0.0, env = 0.0, redHold = 1.0;
        int takes = 0, format = 0, hop = 0; bool snap = true, pedal = false, porta = false; std::uint32_t seed = 0x9e3779b9u, count = 0;
    };
}
