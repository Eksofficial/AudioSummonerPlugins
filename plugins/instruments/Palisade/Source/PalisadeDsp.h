#pragma once

// Palisade's kit engine: the row behind the Summoner Kit's Dsp contract.
//  - Every key strikes a stake at the sample it falls on, with no latency (keyOf in PalisadeParams.h). From key 48 the last stake is played as a melody, by eight
//    voices of its own that stand outside the rail.
//  - The hand that presses: the pitch wheel upwards, the mod wheel and pressure bend every stake (polyphonic pressure only its own); the pitch wheel downwards tunes down.
//  - The stones (PalisadeStones.h) follow the host's beat while it plays, otherwise the beat they were dropped on.
//  - The step sequencer (SkSteps.h) has a row for each stake and a stroke for each step; a marked step drops the stones. A step and a MIDI note sound alike.
//  - The window reads the row from Trace, without locks.

#include <atomic>
#include <vector>
#include "SkInstrument.h"
#include "SkSpatial.h"
#include "SkSteps.h"
#include "PalisadeParams.h"
#include "PalisadeYard.h"

namespace pal
{
    struct Trace      // (single numbers, each written whole by the audio thread)
    {
        static constexpr int kEvents = 128;
        std::atomic<float> env[kStakes] {}, press[kStakes] {}, wet { 0.0f }; std::atomic<std::uint32_t> evAt { 0 };
        std::atomic<int> evStake[kEvents] {}, evStroke[kEvents] {}, evBy[kEvents] {}; std::atomic<float> evValue[kEvents] {};
        std::atomic<int> on[Stones::kMost] {}, from[Stones::kMost] {}, to[Stones::kMost] {}; std::atomic<float> gone[Stones::kMost] {}, high[Stones::kMost] {};
        void event (int stake, int stroke, int by, double v)
        {
            const auto i = evAt.load (std::memory_order_relaxed), q = i % kEvents; const auto rl = std::memory_order_relaxed;
            evStake[q].store (stake, rl); evStroke[q].store (stroke, rl); evBy[q].store (by, rl); evValue[q].store ((float) v, rl); evAt.store (i + 1, std::memory_order_release);
        }
    };

    class Dsp
    {
    public:
        // events from the window (SkProcessor::postEvent): evStrike (stake, velocity 0..1, stroke), evStone (stake, velocity), evCatch, evPress (stake, how far 0..1), evLetGo (stake), evPanic
        enum Event { evStrike = 1, evStone, evCatch, evPress, evLetGo, evPanic };
        static constexpr int kByStone = 3, kVoices = 8;                                            // Trace::evBy: a striker (With), or a stone
        struct View { int stake = 0, awake = 0, format = 0; float reduction = 1.0f, bpm = 120.0f; };

        Dsp() { preparePattern (steps); }
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine with `dsp = pristine`: silence and the clean copy's takes; nothing is allocated
        Dsp& operator= (const Dsp& o) { if (this != &o) { seed = o.seed; reset(); } return *this; }

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0; row.prepare (rate); for (auto& v : voice) v.prepare (rate); yard.prepare (rate); player.prepare (rate);
            smooth = 1.0 - std::exp (-1.0 / (0.008 * rate)); limC = std::pow (0.9997, 48000.0 / rate); subC = 1.0 - std::exp (-kTau * 90.0 / rate); hop = std::max (1, (int) std::lround (rate / 500.0)); reset();
        }
        void reset()
        {
            quiet(); player.reset(); hopN = 0; for (auto& c : count) c = 0; snap = true; bend = wheel = mod = chan = 0.0; for (auto& p : poly) p = 0; for (auto& p : handAt) p = 0; redHold = 1.0; nHands = 0; for (auto& t : thrown) t.clear(); pos = 0; turn = 0;
        }
        void regenerate (unsigned int s) { seed = s ? s : 0x9e3779b9u; for (auto& c : count) c = 0; }
        void setOutput (sk::OutMode m, double lfeSend) { format = m == sk::OutMode::surround71 ? 2 : m == sk::OutMode::surround51 ? 1 : 0; lfe = std::clamp (lfeSend, 0.0, 1.0); }
        void setTransport (double b, double ppq, bool playing) { if (b > 1.0 && std::isfinite (b)) bpm = b; host = playing && std::isfinite (ppq); if (host) pos = ppq; player.begin (steps, bpm, ppq, playing); }
        sk::steps::Pattern& pattern() const { return steps; }
        std::string saveExtra() const { return steps.save(); }
        bool loadExtra (const std::string& s) { steps.load (s); return true; }
        void command (int) {}
        int getLatencySamples() const { return 0; }

        void setParams (const float* v)
        {
            if (v != raw) std::copy (v, v + kNumParams, raw);
            float w[kNumParams]; std::copy (raw, raw + kNumParams, w); for (int i = 0; i < kStakes; ++i) if (thrown[i].any) for (int k = 0; k < 5; ++k) { const int q = at (i, kDials[k]); w[q] = sk::scatter::moved (kParams[q], w[q], thrown[i].off[k]); }
            if (thrown[last].any) for (int k = 5; k < kNumDials; ++k) w[kDials[k]] = sk::scatter::moved (kParams[kDials[k]], w[kDials[k]], thrown[last].off[k]);
            const double wide = w[pWidth] * 0.01;
            for (int i = 0; i < kStakes; ++i)
            {
                auto s = skinOf (w, i); skin[i] = s; s.hz *= std::exp2 (bend / 12.0); row[i].setSkin (s); const double g = std::pow (10.0, w[at (i, oLevel)] * 0.05), a = (wide * (i - 3.5) / 3.5 + 1.0) * kPi / 4; tl[i] = g * std::cos (a) * 1.41421356; tr[i] = g * std::sin (a) * 1.41421356;
                static constexpr double kGive[kNumMaterials] = { 0.90, 0.98, 1.0, 0.95, 0.97, 0.98 }; stones.keeps[i] = kGive[s.material];
            }
            for (int i = 0; i < kVoices; ++i) if (! voice[i].asleep()) { auto s = skin[of[i]]; s.hz = noteHz[i] * std::exp2 (bend / 12.0); voice[i].setSkin (s); }
            row.setRail (w[pRail] * 0.01); set.count = pick (w[pStones], 4); set.path = pick (w[pPath], kNumPaths); set.grid = kGrid[pick (w[pSnap], 7)]; set.bounce = w[pBounce] * 0.01; set.pace = w[pPace]; each = w[pThrow] > 0.5f; if (set.count == 0) stones.clear();
            const double d = w[pDrive] * 0.01; tDrive = 0.35 + 5.0 * d * d + 0.6 * d; tMake = 1.0 / (tDrive * (1.0 - 0.55 * d)); tWet = 1.3 * std::pow (w[pYard] * 0.01, 1.4); if (yardT != w[pYardTime]) { yardT = w[pYardTime]; yard.setTime (yardT); }
            velSens = v[pVelocity] * 0.01; takes = pick (v[pTakes], 3); vary = v[pVary] * 0.01; tGain = 0.75 * std::pow (10.0, v[pVolume] / 20.0);
            if (snap) { gGain = tGain; gDrive = tDrive; gMake = tMake; gWet = tWet; for (int i = 0; i < kStakes; ++i) { gl[i] = tl[i]; gr[i] = tr[i]; } snap = false; }
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            switch (type)
            {
                case 1:
                    if (d2 > 0)
                    {
                        const auto k = keyOf (d1); const double vel = 1.0 - velSens * (1.0 - d2 / 127.0);
                        if (k.kind == keyStake) hit (k.stake, k.stroke, vel, false); else if (k.kind == keyLast) hit (last, k.stroke, vel, false); else if (k.kind == keyStone) drop (last, vel); else if (k.kind == keyStoneAt) drop (k.stake, vel); else if (k.kind == keyCatch) stones.clear(); else if (k.kind == keyTune) tune (d1, vel);
                    }
                    break;
                case 3: stones.clear(); wheel = mod = chan = 0; for (auto& p : poly) p = 0; pressAll(); break;
                case 4: if (d1 == 1) { mod = d2 / 127.0; pressAll(); } break;
                case 5: { const double x = (d1 - 8192) / 8192.0; wheel = std::max (0.0, x); const double was = bend; bend = std::min (0.0, x) * 2.0; if (bend != was) setParams (raw); pressAll(); break; }
                case 6: chan = d1 / 127.0; pressAll(); break;
                case 7: { const auto k = keyOf (d1); if (k.kind == keyStake) { poly[k.stake] = d2 / 127.0; pressAll(); } break; }
                default: break;
            }
        }
        void event (int type, float a, float b, float c)
        {
            const int s = std::isfinite (a) ? std::clamp ((int) a, 0, kStakes - 1) : 0; const double v = std::isfinite (b) ? std::clamp ((double) b, 0.0, 1.0) : 1.0;
            switch (type)
            {
                case evStrike: case evStone: if (nHands < 16) hands[nHands++] = { type, s, std::max (0.02, v), std::isfinite (c) ? std::clamp ((int) c, 0, kNumStrokes - 1) : 0 }; break;      // (played with the next sample: the block's own settings come after its events)
                case evCatch: stones.clear(); break;
                case evPress: handAt[s] = v; pressAll(); break;
                case evLetGo: handAt[s] = 0; pressAll(); break;
                case evPanic: quiet(); break;
                default: break;
            }
        }
        void nudge (double s) { if (! std::isfinite (s)) return; s = std::clamp (s, 0.0, 1.0); stones.shake (s); for (int i = 0; i < kStakes; ++i) { Blow b; b.vel = 0.2 * std::sqrt (s); b.stick = 1; b.soft = 1.5; b.take = (std::uint32_t) i + 1u; row[i].strike (b); } awake = true; }   // the ground shakes (a kick in another machine)

        inline void process (double, double, double* out)
        {
            if (nHands > 0) { const int n = nHands; nHands = 0; for (int i = 0; i < n; ++i) { const auto q = hands[i]; if (q.type == evStone) drop (q.stake, q.vel); else hit (q.stake, q.stroke, q.vel, false); } }
            player.tick (steps, [this] (const sk::steps::Hit& h) { const double vel = 1.0 - velSens * (1.0 - h.velocity / 127.0); if (h.on) hit (h.lane, h.stroke, vel, false); if (h.mark) drop (h.lane, vel); }, [] (int) {});
            const double bps = bpm / 60.0; if (stones.flying()) stones.tick (set, pos, bps, 1.0 / rate, [this] (int s, double v) { hit (s, open, v, true); }); pos += bps / rate;
            for (int c = 0; c < 8; ++c) out[c] = 0.0;
            gGain += (tGain - gGain) * smooth; if (! awake) { env *= limC; if (++hopN >= hop) { hopN = 0; tell(); } return; }

            gDrive += (tDrive - gDrive) * smooth; gMake += (tMake - gMake) * smooth; gWet += (tWet - gWet) * smooth;
            float b[kStakes]; float* y[kStakes]; for (int i = 0; i < kStakes; ++i) y[i] = &b[i]; row.render (y, 1); double l = 0, r = 0;
            for (int i = 0; i < kStakes; ++i) { gl[i] += (tl[i] - gl[i]) * smooth; gr[i] += (tr[i] - gr[i]) * smooth; l += b[i] * gl[i]; r += b[i] * gr[i]; }
            for (int i = 0; i < kVoices; ++i) if (sings[i]) { float q; voice[i].render (&q, nullptr, 1); const double v = q * Stake::kLevel; l += v * gl[of[i]]; r += v * gr[of[i]]; }
            l = driveL.process (l, gDrive) * gMake; r = driveR.process (r, gDrive) * gMake; const auto w = yard.process (l + r); l += w.l * gWet; r += w.r * gWet;
            double o[8] = { l, r, 0, 0, 0, 0, 0, 0 };
            if (format != 0)
            {
                const double mid = 0.5 * (l + r); o[0] = 0.9 * l - 0.15 * mid; o[1] = 0.9 * r - 0.15 * mid; o[2] = 0.45 * mid; sub1 += (mid - sub1) * subC; sub2 += (sub1 - sub2) * subC; o[3] = sub2 * lfe;
                if (format == 1) { o[4] = gWet * (w.back[0] + 0.5 * w.back[2]); o[5] = gWet * (w.back[1] + 0.5 * w.back[3]); } else { o[4] = gWet * w.back[0]; o[5] = gWet * w.back[1]; o[6] = 0.9 * gWet * w.back[2]; o[7] = 0.9 * gWet * w.back[3]; }
            }
            // the limiter, linked over every speaker: it catches a peak on its own sample, so nothing is delayed
            double pk = 0.0; for (auto& q : o) { q *= gGain; pk = std::max (pk, std::abs (q)); }
            if (! std::isfinite (pk)) { quiet(); return; }
            env = std::max (pk, env * limC); const double red = 1.0 / std::max (1.0, env / 0.95); redHold = std::min (redHold, red); for (int c = 0; c < 8; ++c) out[c] = o[c] * red;
            if (++hopN >= hop)
            {
                hopN = 0; bool any = yard.loud() > 2.0e-5; for (int i = 0; i < kStakes; ++i) any = any || ! row[i].asleep(); for (int i = 0; i < kVoices; ++i) { sings[i] = ! voice[i].asleep(); any = any || sings[i]; }
                if (! any) { awake = false; yard.reset(); driveL.last = driveR.last = 0; } tell();
            }
        }

        void fillView (View& v) { v.stake = last; v.awake = awake ? 1 : 0; v.format = format; v.reduction = (float) redHold; redHold = 1.0; v.bpm = (float) bpm; }
        bool sounding() const { return nHands > 0 || awake || stones.flying(); }
        bool pending() const { return nHands > 0 || stones.flying(); }
        void skipTakes (int k) { for (auto& c : count) c = (std::uint32_t) std::max (0, k); }
        const Trace& motionTrace() const { return trace; }
        const Stones& stonesNow() const { return stones; }
        int lastStake() const { return last; }

    private:
        static int pick (float v, int n) { return std::clamp ((int) std::lround (v), 0, n - 1); }
        void quiet() { row.reset(); for (auto& v : voice) v.reset(); for (auto& s : sings) s = false; yard.reset(); stones.clear(); env = sub1 = sub2 = 0.0; driveL.last = driveR.last = 0; awake = false; nHands = 0; pressAll(); }
        void pressAll() { const double all = std::max ({ wheel, mod, chan }); for (int i = 0; i < kStakes; ++i) row[i].setPress (std::max ({ all, poly[i], handAt[i] })); for (int i = 0; i < kVoices; ++i) voice[i].setPress (std::max (all, handAt[of[i]])); }
        std::uint32_t takeSeed (int stake)
        {
            auto& c = count[stake]; const std::uint32_t n = takes == 1 ? 0u : takes == 2 ? c % 8u : c; ++c;
            std::uint32_t s = (seed + (std::uint32_t) stake * 0x632BE5ABu) * 0x9E3779B1u + (n + 1u) * 0x85EBCA77u; s ^= s >> 15; s *= 0x2C1B3C6Du; s ^= s >> 12; return s | 1u;
        }
        Blow blow (int stake, int stroke, double vel, bool stone, std::uint32_t take)
        {
            Rng r; r.seed (take, 7); const int by = pick (raw[at (stake, oWith)], kNumWith); Blow b; b.stroke = stroke; b.take = take; b.vel = std::clamp (vel * (1.0 + 0.35 * vary * r.b()), 0.02, 1.0);
            b.stick = stone || by != byHand ? 1.0 : 0.0; b.soft = (stone ? 0.55 : by == byMallet ? 3.2 : 1.0) * (1.0 + 0.3 * vary * r.b()); if (stone) b.vel = std::min (1.0, 0.12 + 0.88 * b.vel); return b;
        }
        void roll (int stake, std::uint32_t take) { bool was = false; for (const auto& t : thrown) was = was || t.any; if (thrown[stake].roll (raw, pRandom, take) || was) setParams (raw); }
        void hit (int stake, int stroke, double vel, bool stone)
        {
            const auto take = takeSeed (stake); if (! stone) last = stake; roll (stake, take); const auto b = blow (stake, stroke, vel, stone, take); row[stake].strike (b); awake = true;
            trace.event (stake, stroke, stone ? kByStone : pick (raw[at (stake, oWith)], kNumWith), b.vel); if (each && ! stone && stroke == open) throwOn (stake, vel, take);
        }
        void drop (int stake, double vel) { if (set.count == 0) { hit (stake, open, vel, true); return; } throwNow (stake, vel, takeSeed (stake)); }
        void throwNow (int stake, double vel, std::uint32_t take) { stones.drop (stake, vel, take, set, pos, bpm / 60.0, host, [this] (int s, double v) { hit (s, open, v, true); }); }
        void throwOn (int stake, double vel, std::uint32_t take) { bool first = true; stones.drop (stake, vel, take, set, pos, bpm / 60.0, host, [this, &first] (int s, double v) { if (! first) hit (s, open, v, true); first = false; }); }   // (the hand has just struck where the first one lands)
        void tune (int note, double vel)
        {
            int v = 0; for (int i = 0; i < kVoices; ++i) { if (sings[i] && noteAt[i] == note && of[i] == last) { v = i; break; } if ((! sings[i] && sings[v]) || (sings[i] == sings[v] && age[i] < age[v])) v = i; }
            const auto take = takeSeed (last); roll (last, take); const bool again = sings[v] && noteAt[v] == note && of[v] == last; if (! again) voice[v].reset(); of[v] = last; noteAt[v] = note; noteHz[v] = hzOf (note); age[v] = ++turn; auto s = skin[last]; s.hz = noteHz[v] * std::exp2 (bend / 12.0); voice[v].setSkin (s);
            pressAll(); const auto b = blow (last, open, vel, false, take); voice[v].strike (b); sings[v] = awake = true; trace.event (last, open, pick (raw[at (last, oWith)], kNumWith), b.vel);
        }
        void tell()
        {
            const auto rl = std::memory_order_relaxed; trace.wet.store (awake ? (float) (yard.loud() * gWet) : 0.0f, rl);
            for (int i = 0; i < kStakes; ++i) { double e = awake ? row[i].loudness() : 0.0; if (awake) for (int k = 0; k < kVoices; ++k) if (sings[k] && of[k] == i) e = std::max (e, voice[k].loudness()); trace.env[i].store ((float) e, rl); trace.press[i].store ((float) std::max ({ wheel, mod, chan, poly[i], handAt[i] }), rl); }
            for (int i = 0; i < Stones::kMost; ++i) { const auto& s = stones.stone[(size_t) i]; trace.on[i].store (s.on ? 1 : 0, rl); trace.from[i].store (s.from, rl); trace.to[i].store (s.to, rl); trace.gone[i].store ((float) std::clamp (1.0 - s.left / std::max (1.0e-6, s.total), 0.0, 1.0), rl); trace.high[i].store ((float) s.high, rl); }
        }

        float raw[kNumParams] {}; sk::scatter::Throw<kNumDials> thrown[kStakes];
        struct Hand { int type, stake; double vel; int stroke; } hands[16] {}; int nHands = 0;   // what the window did since the last block
        Row row; Skin skin[kStakes]; std::array<Stake, kVoices> voice; int of[kVoices] {}, noteAt[kVoices] {}; double noteHz[kVoices] {}; std::uint32_t age[kVoices] {}, turn = 0; bool sings[kVoices] {};
        Stones stones; StoneSet set; Yard yard; Drive driveL, driveR; Trace trace; mutable sk::steps::Pattern steps; sk::steps::Player player; bool host = false, each = false, awake = false;
        double rate = 48000.0, bpm = 120.0, pos = 0, velSens = 0.8, vary = 0.2, bend = 0.0, wheel = 0, mod = 0, chan = 0, poly[kStakes] {}, handAt[kStakes] {}, lfe = 0.3, yardT = -1;
        double tl[kStakes] {}, tr[kStakes] {}, gl[kStakes] {}, gr[kStakes] {}, tDrive = 1, gDrive = 1, tMake = 1, gMake = 1, tWet = 0, gWet = 0, tGain = 0.75, gGain = 0.75, smooth = 0.01, limC = 0.9997, env = 0.0, redHold = 1.0, subC = 0.01, sub1 = 0.0, sub2 = 0.0;
        int takes = 0, format = 0, hop = 96, hopN = 0, last = 0; bool snap = true; std::uint32_t seed = 0x9e3779b9u, count[kStakes] {};
    };
}
