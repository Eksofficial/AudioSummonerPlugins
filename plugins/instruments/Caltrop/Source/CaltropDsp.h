#pragma once

// Caltrop's kit engine: the machine behind the Summoner Kit's Dsp contract.
//  - One machine, as a hat or a snare is one instrument: every key strikes the same drum or plate at the sample it falls on, with no
//    latency, and whatever is still ringing goes on ringing or is choked by the lid. See padOf (CaltropParams.h) for the keys.
//  - The mod wheel opens the lid and a foot pedal (CC 4) shuts it, while it rings.
//  - The strike stays in the middle. Width spreads the rattle, the high ringing of the plates and the yard. On a 5.1 or 7.1 track the
//    hit sits across the front with some of it in the centre, the rattle and the yard come from all round, and the LFE Send feeds the sub.
//  - The step sequencer (SkSteps.h) plays the pad of its key; a step marked with a ring plays the lid the other way (openOf), as an open hat
//    between shut ones. It comes before the machine in process(), so a step and a MIDI note sound alike.
//  - Three rows (0.3.0): the sequencer's first row plays the sound of the window, the second and third a sound of their own (a preset, or one kept
//    from the window), each on a machine of its own (Core). A row that is not played costs nothing.
//  - The window reads the machine from Trace, without locks.

#include <atomic>
#include <bitset>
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

    // one machine with what comes after it, up to the limiter that all rows share
    struct Core
    {
        Machine machine_; Pars live; Yard yard; Hex hex;
        double velSens = 0.8, tune = 0.0, keyTune = 0.0, bend = 0.0, lfe = 0.3, tYard = 0, tWidth = 0.5, tGain = 0.9, gYard = 0, gWidth = 0.5, gGain = 0.9, smooth = 0.01, subC = 0.01, sub1 = 0.0, sub2 = 0.0;
        float raw[kNumParams] {}; sk::scatter::Throw<kNumDials> thrown; double tempo = 120.0, volume = 1.0;
        int takes = 0, format = 0, lastNote = -1; bool snap = true; std::uint32_t seed = 0x9e3779b9u, count = 0;

        void prepare (double sr) { machine_.prepare (sr); yard.prepare (sr); hex.prepare (sr); smooth = 1.0 - std::exp (-1.0 / (0.008 * sr)); subC = 1.0 - std::exp (-kTau * 90.0 / sr); }
        void reset() { machine_.reset(); yard.reset(); hex.reset(); sub1 = sub2 = 0.0; count = 0; snap = true; bend = keyTune = 0.0; lastNote = -1; byHand.reset(); thrown.clear(); }
        void setOutput (int f, double send) { format = f; lfe = send; machine_.setWidth (f == 0 ? 1 : 2); }
        void setParams (const float* v, double bpm, double level = 1.0)
        {
            if (v != raw) std::copy (v, v + kNumParams, raw);
            tempo = bpm; volume = level; float w[kNumParams]; if (thrown.any) { std::copy (raw, raw + kNumParams, w); thrown.apply (w, kParams, kDials); v = w; }
            live = toPars (v, bpm); tune = live.tune; send();
            velSens = v[pVelocity] / 100.0; takes = (int) (v[pTakes] + 0.5f);
            tYard = v[pYard] / 100.0; tWidth = v[pWidth] / 100.0; tGain = 0.9 * std::pow (10.0, v[pVolume] / 20.0) * level; yard.setLength (v[pYardTime]);
            hex.set ((int) (v[pHexKind] + 0.5f), v[pHex] / 100.0, v[pCut], v[pReso] / 100.0);
            if (snap) { hex.reset(); gYard = tYard; gWidth = tWidth; gGain = tGain; snap = false; }
        }
        void noteOn (int note, int velocity, bool other = false) { const auto k = padOf (note); keyTune = k.tune; lastNote = note; hit (other ? otherLid (k.how) : k.how, 1.0 - velSens * (1.0 - velocity / 127.0), false); }
        void noteOff (int note) { if (note == lastNote) { machine_.release(); lastNote = -1; } }
        std::bitset<128> byHand;                                        // MIDI keys that are down: a step's end does not let them go
        bool sounding() const { return machine_.isAwake() || hex.ringing() || yard.energy > 1.0e-10; }

        // adds itself to o
        inline void process (double* sum)
        {
            Frame f = machine_.process();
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
            for (int c = 0; c < 8; ++c) sum[c] += o[c] * gGain;
        }

        void send() { Pars p = live; p.tune = std::clamp (tune + keyTune + bend, -48.0, 48.0); machine_.setPars (p); }
        std::uint32_t takeSeed()
        {
            const std::uint32_t n = takes == 1 ? 0u : takes == 2 ? count % 8u : count; ++count;
            std::uint32_t s = seed * 0x9E3779B1u + (n + 1u) * 0x85EBCA77u; s ^= s >> 15; s *= 0x2C1B3C6Du; s ^= s >> 12; return s | 1u;
        }
        void hit (int how, double vel, bool single) { const auto take = takeSeed(); const bool was = thrown.any; if (thrown.roll (raw, pRandom, take) || was) setParams (raw, tempo, volume); send(); machine_.reseed (take); if (takes != 0) machine_.settle(); machine_.play (how, std::clamp (vel, 0.02, 1.0), single); }
    };

    class Dsp
    {
    public:
        static constexpr int kRowsHere = 3;
        // events from the window (SkProcessor::postEvent): evStrike (pad, velocity 0..1, 1 = one stick only), evOff, evLid (how high), evLidGo, evPanic, evRow (row, velocity 0..1)
        enum Event { evStrike = 1, evOff, evLid, evLidGo, evPanic, evRow };
        struct View { int pad = 2, awake = 0, rolling = 0, format = 0; float reduction = 1.0f, bpm = 120.0f, tune = 0.0f; };

        Dsp() { steps.voices = kRowsHere; for (int r = 1; r < kRowsHere; ++r) usePreset (r, defaultSound (r)); }
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine with `dsp = pristine`: silence and the clean copy's takes; nothing is allocated
        Dsp& operator= (const Dsp& o) { if (this != &o) { regenerate (o.core[0].seed); reset(); } return *this; }

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0; for (auto& c : core) c.prepare (rate); player.prepare (rate);
            limC = std::pow (0.9997, 48000.0 / rate); hop = std::max (1, (int) std::lround (rate / 500.0));
            reset();
        }
        void reset() { for (auto& c : core) c.reset(); player.reset(); env = 0.0; hopN = 0; redHold = 1.0; nHands = 0; }
        void regenerate (unsigned int s) { s = s ? s : 0x9e3779b9u; for (int r = 0; r < kRowsHere; ++r) { core[r].seed = s + (unsigned) r * 7919u; core[r].count = 0; } }
        void setOutput (sk::OutMode m, double lfeSend) { format = m == sk::OutMode::surround71 ? 2 : m == sk::OutMode::surround51 ? 1 : 0; for (auto& c : core) c.setOutput (format, std::clamp (lfeSend, 0.0, 1.0)); }
        void setTransport (double b, double ppq, bool playing) { if (b > 1.0 && std::isfinite (b)) bpm = b; player.begin (steps, bpm, ppq, playing); }
        // the step sequencer's pattern: the window writes it, it is saved with the session and presets bring their own (Traits presetPattern)
        sk::steps::Pattern& pattern() const { return steps; }
        void nudge (double s) { if (std::isfinite (s)) for (int r = 0; r < kRowsHere; ++r) if (r == 0 || awake[r]) core[r].machine_.nudge (std::clamp (s, 0.0, 1.0)); }   // the ground shakes (a kick in another machine)

        // ---- what the second and the third row play: a preset (its number), or a sound kept from the window (-1). Written by the window
        static int defaultSound (int row) { return row == 1 ? 8 : 15; }                         // Plate hats, Sand shaker
        int rowPreset (int row) const { return sound[row].preset.load(); }
        float rowValue (int row, int param) const { return row > 0 ? sound[row].v[param].load (std::memory_order_relaxed) : 0.0f; }
        // one value of a row's own sound, turned in the window: the row then plays a kept sound, no preset
        void setRowValue (int row, int param, float value) const
        {
            if (row < 1 || row >= kRowsHere || param < 0 || param >= kNumParams || ! std::isfinite (value)) return;
            sound[row].v[param].store (std::clamp (value, kParams[param].lo, kParams[param].hi)); sound[row].preset.store (-1);
        }
        // the row chosen in the window: hand strikes, the lid, the trace and the view are that row's
        void setFocus (int row) const { focus.store (std::clamp (row, 0, kRowsHere - 1)); }
        int focusRow() const { return focus.load (std::memory_order_relaxed); }
        void usePreset (int row, int preset) const { preset = std::clamp (preset, 0, kNumPresets - 1); put (row, sk::presetValues (presets()[(size_t) preset], kParams, kNumParams).data(), preset); steps.laneKey[row].store (keyOf (presetExtra (preset).pad)); }
        void keepSound (int row, const float* v, int pad) const { put (row, v, -1); steps.laneKey[row].store (keyOf (pad)); }
        std::string saveExtra() const
        {
            auto s = steps.save() + ";rows1"; char b[32];
            for (int r = 1; r < kRowsHere; ++r) { s += ";" + std::to_string (rowPreset (r)); if (rowPreset (r) < 0) for (const auto& q : sound[r].v) { std::snprintf (b, sizeof b, ",%.6g", (double) q.load()); for (char* c = b + 1; *c != 0; ++c) if (*c == ',') *c = '.'; s += b; } }
            return s;
        }
        bool loadExtra (const std::string& s)
        {
            const auto at = s.find (";rows1;"); steps.load (at == std::string::npos ? s : s.substr (0, at)); int keys[kRowsHere]; for (int r = 1; r < kRowsHere; ++r) { keys[r] = steps.laneKey[r].load(); usePreset (r, defaultSound (r)); }
            steps.laneKey[0].store (-1); if (at == std::string::npos) return true;
            const char* p = s.c_str() + at + 7;
            for (int r = 1; r < kRowsHere; ++r)
            {
                char* e = nullptr; const long n = std::strtol (p, &e, 10); if (e == p) break; p = e;
                if (n >= 0) usePreset (r, (int) std::min<long> (n, kNumPresets - 1));
                else
                {
                    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
                    for (int i = 0; i < kNumParams && *p == ','; ++i) { const double x = number (++p, p); if (std::isfinite (x)) v[i] = std::clamp ((float) x, kParams[i].lo, kParams[i].hi); }
                    put (r, v, -1);
                }
                if (keys[r] >= 0) steps.laneKey[r].store (keys[r]);
                while (*p != 0 && *p != ';') ++p; if (*p == ';') ++p;
            }
            return true;
        }
        void command (int) {}
        int getLatencySamples() const { return 0; }

        void setParams (const float* v)
        {
            core[0].setParams (v, bpm); channels = v[pRowChannels] > 0.5f;
            for (int r = 1; r < kRowsHere; ++r)
            {
                level[r] = std::pow (10.0, v[pRow2 + r - 1] / 20.0);
                if (! awake[r] && ! player.isRunning() && ! channels && r != focusRow() && ! core[r].sounding()) continue;
                float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = sound[r].v[i].load (std::memory_order_relaxed);
                core[r].setParams (w, bpm, level[r]);
            }
        }

        void midiEvent (int type, int channel, int d1, int d2)
        {
            auto& c = core[channels ? std::clamp (channel - 1, 0, kRowsHere - 1) : 0];
            switch (type)
            {
                case 1: if (d2 > 0) { wake (c); c.byHand.set ((size_t) (d1 & 127)); c.noteOn (d1, d2); break; } [[fallthrough]];
                case 2: c.byHand.reset ((size_t) (d1 & 127)); c.noteOff (d1); break;
                case 3: for (auto& q : core) { q.machine_.release(); q.lastNote = -1; q.byHand.reset(); } break;
                case 4: if (d1 == 1 || d1 == 4) { const double u = d1 == 1 ? d2 / 127.0 : 1.0 - d2 / 127.0; c.machine_.lidTo (-0.9 + u * (1.15 + 1.9 * c.live.gap)); } break;
                case 5: c.bend = (d1 - 8192) / 8192.0 * 2.0; c.send(); break;
                default: break;
            }
        }
        void event (int type, float a, float b, float c)
        {
            auto& m = core[focusRow()].machine_;
            switch (type)
            {
                case evRow: case evStrike: case evOff: if (nHands < 16) hands[nHands++] = { type, std::clamp ((int) a, 0, (int) asItIs), std::isfinite (b) ? std::clamp ((double) b, 0.02, 1.0) : 1.0, c > 0.5f }; if (type == evRow) awake[std::clamp ((int) a, 0, kRowsHere - 1)] = true; break;   // (played with the next sample: the block's settings come first)
                case evLid:    if (std::isfinite (a)) m.lidTo (a); break;
                case evLidGo:  m.letLidGo(); break;
                case evPanic:  for (auto& q : core) { q.machine_.reset(); q.send(); q.yard.reset(); q.hex.reset(); q.byHand.reset(); } break;
                default: break;
            }
        }

        inline void process (double, double, double* out)
        {
            const int f = focusRow();
            if (f != struckRow) { if (core[struckRow].lastNote < 0) core[struckRow].machine_.release(); struckRow = f; }   // (a pad held by hand lets go with its row)
            if (nHands > 0)
            {
                for (int i = 0; i < nHands; ++i)
                {
                    const auto& q = hands[i]; auto& c = core[q.type == evRow ? std::min (q.pad, kRowsHere - 1) : f];
                    if (q.type == evStrike) { wake (c); c.keyTune = 0.0; c.lastNote = -1; c.hit (q.pad, q.vel, q.single); } else if (q.type == evRow) { wake (c); c.noteOn (steps.noteOf (sk::steps::Pattern::cell (q.pad, 0)), (int) std::lround (q.vel * 127.0)); } else c.machine_.release();
                }
                nHands = 0;
            }
            player.tick (steps, [this] (const sk::steps::Hit& h) { auto& c = core[h.lane]; wake (c); c.noteOn (h.note, h.velocity, h.mark); }, [this] (int n) { for (auto& c : core) if (c.lastNote == n && ! c.byHand[(size_t) (n & 127)]) c.noteOff (n); });
            double o[8] = { 0, 0, 0, 0, 0, 0, 0, 0 }; auto& m = core[f].machine_;
            for (int r = 0; r < kRowsHere; ++r)
            {
                if (r > 0 && ! awake[r] && r != f) continue;
                core[r].process (o); auto& q = core[r].machine_;
                if (r == f) for (int e = 0; e < q.nEv; ++e) trace.event (q.ev[e].kind, (float) q.ev[e].value, q.ev[e].stick);
                q.nEv = 0;
                if (r > 0 && awake[r] && hopN == 0 && ! core[r].sounding() && ! q.pending()) awake[r] = false;
            }
            // the preview's limiter, linked over every speaker: it catches a peak on its own sample, so nothing is delayed
            double pk = 0.0; for (auto& q : o) pk = std::max (pk, std::abs (q));
            env = std::max (pk, env * limC); const double red = 1.0 / std::max (1.0, env / 0.95); redHold = std::min (redHold, red);
            for (int c = 0; c < 8; ++c) out[c] = o[c] * red;

            trace.hear ((float) (0.5 * (out[0] + out[1])));
            if (++hopN >= hop)
            {
                hopN = 0; const auto rl = std::memory_order_relaxed; trace.lid.store ((float) m.lid(), rl); trace.struck.store (m.isAwake() ? (float) m.struck() : 0.0f, rl); trace.rattle.store (m.isAwake() ? (float) m.rattle() : 0.0f, rl);
                trace.shaking.store ((float) m.shaking(), rl); for (int i = 0; i < Trace::kThings; ++i) trace.thing[i].store ((float) m.height (i), rl);
            }
        }

        void fillView (View& v)
        {
            const auto& c = core[focusRow()]; const auto& m = c.machine_; v.pad = m.pad(); v.awake = m.isAwake() ? 1 : 0; v.rolling = m.rolling() || m.shaking() != 0.0 ? 1 : 0;
            v.format = format; v.reduction = (float) redHold; redHold = 1.0; v.bpm = (float) bpm; v.tune = (float) (c.tune + c.keyTune + c.bend);
        }

        bool sounding() const { bool s = nHands > 0 || core[0].sounding(); for (int r = 1; r < kRowsHere; ++r) s = s || awake[r]; return s; }
        bool pending() const { bool s = nHands > 0; for (const auto& c : core) s = s || c.machine_.pending(); return s; }        // is a hit still to come?
        void skipTakes (int k) { for (auto& c : core) c.count = (std::uint32_t) std::max (0, k); }
        const Trace& motionTrace() const { return trace; }
        const Machine& machine (int row = 0) const { return core[row].machine_; }        // (tests)

    private:
        struct Sound { std::atomic<float> v[kNumParams] {}; std::atomic<int> preset { 0 }; };
        void put (int row, const float* v, int preset) const { auto& s = sound[std::clamp (row, 1, kRowsHere - 1)]; for (int i = 0; i < kNumParams; ++i) s.v[i].store (v[i]); s.preset.store (preset); }
        static double number (const char* p, const char*& after)       // (not strtod: it reads a comma in some countries)
        {
            double x = 0.0, scale = 1.0; bool minus = false, dot = false; if (*p == '-') { minus = true; ++p; }
            for (; (*p >= '0' && *p <= '9') || (*p == '.' && ! dot); ++p) { if (*p == '.') { dot = true; continue; } x = x * 10.0 + (*p - '0'); if (dot) scale *= 10.0; }
            x /= scale; if (*p == 'e' || *p == 'E') { char* e = nullptr; const long k = std::strtol (p + 1, &e, 10); p = e; x *= std::pow (10.0, (double) std::clamp<long> (k, -30, 30)); }
            after = p; return minus ? -x : x;
        }
        void wake (Core& c)
        {
            const int r = (int) (&c - core); if (r == 0 || awake[r]) return;
            awake[r] = true; float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = sound[r].v[i].load (std::memory_order_relaxed); c.setParams (w, bpm, level[r]);
        }

        struct Hand { int type, pad; double vel; bool single; } hands[16] {}; int nHands = 0;   // what the window did since the last block
        Core core[kRowsHere]; mutable Sound sound[kRowsHere]; bool awake[kRowsHere] {}, channels = false; double level[kRowsHere] { 1.0, 1.0, 1.0 };
        mutable std::atomic<int> focus { 0 }; int struckRow = 0;
        Trace trace; mutable sk::steps::Pattern steps; sk::steps::Player player;
        double rate = 48000.0, bpm = 120.0, limC = 0.9997, env = 0.0, redHold = 1.0; int format = 0, hop = 96, hopN = 0;
    };
}
