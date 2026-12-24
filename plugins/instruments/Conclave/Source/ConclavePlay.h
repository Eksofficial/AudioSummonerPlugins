#pragma once
// Conclave: the players (brief, section 8.1). Keys > chord player > arpeggiator > note routing, and the stutter's timing. Plain C++, no allocation, no locks.
//
// How to run it: setTransport() with the host's position at the start of the next block() (as often as the host says), midiEvent() with offsets from that same start, then block().
// Any split into blocks gives the same events at the same samples. All times come from the beat clock: the host's while it plays, own tempo when Tempo is Own, a free run while the host stands still.
//
// Promises: every note-on is followed by exactly one note-off with the same channel, note and mask; a key and channel never sound twice at once (the first is ended before the second);
// stop, a jump, a loop, all-notes-off, a switched player or a lifted latch end what they must in the same block.
//
// The arpeggiator. A step set by hand (Steps set by hand on, note 0..127) is played as drawn when the lowest held key is C3 (60) and moves with that key; note -1 follows the order. Each lane repeats after
// min (its own length, Steps) steps. Lanes 0 note, 1 octave, 2 velocity (100 = as played), 3 length (% of the gate), 4 chance, 5 slide, 6 layer (0 = as routed, 1..8 = only that one). Locks belong to
// randomising (randomise below); playing ignores them. A note ends where the next begins unless that one slides: then the old one ends just after (legato), and the same key simply goes on.
// Lengths and gate over 100 % ring through rests. A chain gives each entry one full pattern length, counted from bar 1 of the host.
#include "ConclaveMod.h"

namespace cnc
{
    namespace ply
    {
        inline const std::int8_t kScale[8][7] = { { 0,2,4,5,7,9,11 }, { 0,2,3,5,7,9,10 }, { 0,1,3,5,7,8,10 }, { 0,2,4,6,7,9,11 }, { 0,2,4,5,7,9,10 }, { 0,2,3,5,7,8,10 }, { 0,1,3,5,6,8,10 }, { 0,2,3,5,7,8,11 } };
        inline const std::int8_t kDegrees[7][7] = { { 0,2,4 }, { 0,2,4,6 }, { 0,2,4,6,8 }, { 0,2,4,6,8,10 }, { 0,2,4,6,8,10,12 }, { 0,1,4 }, { 0,3,4 } };
        inline const std::int8_t kDegreeN[7] = { 3, 4, 5, 6, 7, 3, 3 }, kChromatic[7][7] = { { 0,4,7 }, { 0,4,7,10 }, { 0,4,7,10,14 }, { 0,4,7,10,14,17 }, { 0,4,7,10,14,17,21 }, { 0,2,7 }, { 0,5,7 } };

        inline void sort (int* a, int n) { for (int i = 1; i < n; ++i) for (int j = i; j > 0 && a[j - 1] > a[j]; --j) std::swap (a[j - 1], a[j]); }

        // What one key gives: up to 7 notes, low to high. For the player and for the picture on RITES. Chord player settings only; a key outside the scale counts as the scale note below it.
        inline int chordOf (const State& s, int key, int* out)
        {
            const int root = (int) s.get (glob (uKey)), mode = (int) s.get (glob (uMode)), kind = std::min (7, (int) s.get (glob (uChord))); int raw[7], n = 0;
            if (mode >= 8) { if (kind == 7) { raw[n++] = key; for (int i = 0; i < 7 && n < 7; ++i) if (const int c = s.customChord[(size_t) ((key - root + 120) % 7)][(size_t) i]) raw[n++] = key + c; } else for (; n < kDegreeN[kind]; ++n) raw[n] = key + kChromatic[kind][n]; }
            else
            {
                const auto* sc = kScale[mode]; const int rel = key - root + 120, oct = rel / 12, pc = rel % 12; int d = 6; while (sc[d] > pc) --d; const int base = root - 120 + 12 * oct;
                if (kind == 7) { raw[n++] = base + sc[d]; for (int i = 0; i < 7 && n < 7; ++i) if (const int c = s.customChord[(size_t) d][(size_t) i]) raw[n++] = base + sc[d] + c; }   // customChord[degree][]: semitones above that degree's root; 0 = unused
                else for (; n < kDegreeN[kind]; ++n) { const int q = d + kDegrees[kind][n]; raw[n] = base + 12 * (q / 7) + sc[q % 7]; }
            }
            sort (raw, n);
            switch ((int) s.get (glob (uVoicing)))
            {
                case 1: for (int i = 1; i < n; i += 2) raw[i] += 12; break;                               // open
                case 2: if (n >= 3) raw[n - 2] -= 12; break;                                              // drop 2
                case 3: if (n >= 2) { raw[0] -= 12; for (int i = 1; i < n; i += 2) raw[i] += 12; } break;  // spread
                default: break;
            }
            sort (raw, n); const int sp = (int) s.get (glob (uChordSpread)); for (int i = 0; i < n; ++i) raw[i] += 12 * (i * sp / std::max (1, n));
            sort (raw, n); int m = 0; for (int i = 0; i < n; ++i) if (raw[i] >= 0 && raw[i] < 128 && (m == 0 || out[m - 1] != raw[i])) out[m++] = raw[i];
            return m;
        }
    }

    struct Players
    {
        // type as SkInstrument.h: 1 on, 2 off, 3 all off, 4 cc (note = controller, velocity 0..1), 5 bend (velocity -1..1), 6 channel press, 7 key press (velocity 0..1).
        // slide: legato, the note before is still down. lengthSamples: how long the note will last when that is known (arpeggiator), else 0.
        struct Out { int type; int ch, note; float velocity; int offset; std::uint8_t layerMask; bool slide; float lengthSamples; };
        // A change of the running stutter block. lane -1 none, 0 repeat, 1 reverse, 2 tape stop, 3 freeze, 4 silence; since: samples since that block began (over 0 after a jump); length of the block and of one grid step, in samples; arg as drawn
        struct Stut { int offset = 0, lane = -1, block = -1, arg = 0; float since = 0, length = 0, grid = 0; };

        void prepare (double rate) { sr = rate; reset(); }
        void reset()
        {
            now = cur = blockStart = anchorS = hostAnchorS = 0; anchorB = hostAnchorB = shift = 0; bpm = hostBpm = hostBpmWas = 120; hostPlaying = hostPlayNew = newT = wasOwn = overflow = false; nIn = nPend = nSound = nOut = nStut = nHeld = 0;
            for (auto& k : keys) k.used = false; pedalOut = 0; pedal = arpOn = arpWas = latch = latchWas = false; counter = rotate = strumTurn = orderNo = 0; idle = firstStep = true; origin = kNext = 0; playedStep = kNone; lastBar = -1; joinUntil = -1; curStep = -1; curPat = curChain = 0; stepBWas = -1;
            stOn = stMust = false; stStart = 0; stCur = 0; stPos = -1; stBlock = -1; stCycle = 0;
        }
        void setTransport (double newBpm, double ppq, bool play) { if (newBpm > 1 && newBpm < 2000) hostBpm = newBpm; hostPpq = std::isfinite (ppq) ? ppq : 0.0; hostPlayNew = play; newT = true; }
        void midiEvent (int type, int ch, int d1, int d2, int offset)
        {
            if (type == 1 && d2 == 0) type = 2;
            const bool lifts = type == 2 || type == 3 || (type == 4 && ((d1 == 64 && d2 < 64) || d1 == 120 || d1 == 123));   // what ends a sound
            if (nIn >= (type < 4 || lifts ? kIn : kIn - 128)) { if (lifts) overflow = true; return; }   // full: controllers give way first; everything is ended rather than a note-off or a pedal-up lost
            const In e { now + std::max (0, offset), type, std::min (16, std::max (1, ch)), d1, d2 }; int i = nIn++; while (i > 0 && in[(size_t) i - 1].t > e.t) { in[(size_t) i] = in[(size_t) i - 1]; --i; } in[(size_t) i] = e;
        }

        int block (const State& s, const float* host, int n, Out* out, int cap)
        {
            (void) host; blockStart = cur = now; const std::int64_t end = now + n; nStut = 0; readSettings (s); transport();
            if (overflow) { overflow = false; allOff (now); nIn = 0; }
            // in order of time; at one sample: notes that end, then keys, then late notes, then the step
            for (;;)
            {
                std::int64_t t = end; int what = 0;
                for (int i = 0; i < nSound; ++i) if (sound[(size_t) i].off < t) { t = sound[(size_t) i].off; what = 1; }
                if (nIn > 0 && in[0].t < t) { t = in[0].t; what = 2; }
                for (int i = 0; i < nPend; ++i) if (pend[(size_t) i].t < t) { t = pend[(size_t) i].t; what = 3; }
                if (arpOn && ! idle) { const std::int64_t k = stepSample (kNext); if (k < t) { t = k; what = 4; } }
                if (what == 0) break;
                t = cur = std::max (t, cur);
                if (what == 1) endDue (t);
                else if (what == 2) { const In e = in[0]; --nIn; for (int i = 0; i < nIn; ++i) in[(size_t) i] = in[(size_t) i + 1]; input (s, e, t); }
                else if (what == 3) duePending (t);
                else step (s, t);
            }
            runStutter (s, end);
            const int m = std::min (cap, nOut); for (int i = 0; i < m; ++i) { out[i] = outQ[(size_t) i].o; out[i].offset = (int) std::max<std::int64_t> (0, std::min<std::int64_t> (outQ[(size_t) i].t - blockStart, n - 1)); }
            for (int i = m; i < nOut; ++i) outQ[(size_t) (i - m)] = outQ[(size_t) i];   // what does not fit comes first next time
            nOut -= m; now = end; return m;
        }
        // Changes of the stutter within the last block(), in order. Audio is the caller's: play what Stut says from its offset on.
        int stutter (Stut* out, int cap) const { const int m = std::min (cap, nStut); for (int i = 0; i < m; ++i) out[i] = stq[(size_t) i]; return m; }

        void fillView (View& v) const
        {
            v.arpStep = arpOn && ! idle ? curStep : -1; v.arpPattern = curPat; v.chainPos = curChain; v.stutPos = stPos; v.keyLit.fill (0); v.held.fill (-1); int n = 0;
            for (int i = 0; i < nSound; ++i) { const auto& q = sound[(size_t) i]; int l = 0; while (l < 7 && ! (q.mask >> l & 1)) ++l; v.keyLit[(size_t) q.note] = (std::uint8_t) (l + 1); }
            if (arpOn) for (int i = 0; i < nHeld; ++i) { if (n < 16) v.held[(size_t) n] = (std::int8_t) held[(size_t) i].note; ++n; }
            else for (int k = 0; k < 128; ++k) if (v.keyLit[(size_t) k]) { if (n < 16) v.held[(size_t) n] = (std::int8_t) k; ++n; }
            v.heldCount = n;   // stutPos: 0..1 along the pattern, -1 = not running
        }
        int sounding() const { return nSound; }

        // ---- message thread: one pattern as the bytes of a MIDI file, played by this very code. keys: what is held (none: a C major triad on C3). Empty when nothing would sound.
        static std::vector<std::uint8_t> patternMidi (const State& state, const float* host, int pattern, const int* heldKeys = nullptr, int numKeys = 0, double fileBpm = 120)
        {
            auto st = std::make_unique<State> (state); auto p = std::make_unique<Players>(); st->set (glob (uArpOn), 1); st->set (glob (uChainOn), 0); st->set (glob (uNextBar), 0); st->set (glob (uPattern), (float) std::min (7, std::max (0, pattern))); st->set (glob (uTempoOwn), 0); st->set (glob (uStutOn), 0);
            const double rate = 48000, B = std::min (300.0, std::max (20.0, fileBpm)); p->prepare (rate); static const int triad[3] = { 60, 64, 67 }; if (! heldKeys || numKeys <= 0) { heldKeys = triad; numKeys = st->get (glob (uChordOn)) > 0.5f ? 1 : 3; }
            const double beats = md::rateBeats ((int) st->get (glob (uArpRate)), (int) st->get (glob (uArpFeel))) * st->get (glob (uArpSteps)) * st->get (glob (uArpRepeat)); const auto total = (std::int64_t) std::llround (beats * 60 / B * rate);
            struct Ev { std::int64_t t; std::uint8_t b[3]; }; std::vector<Ev> ev; Out o[256]; p->setTransport (B, 0, true); for (int i = 0; i < numKeys; ++i) p->midiEvent (1, 1, std::min (127, std::max (0, heldKeys[i])), 100, 0);
            auto take = [&] (int n, std::int64_t at) { for (int k; (k = p->block (*st, host, n, o, 256)) >= 0;) { for (int i = 0; i < k; ++i) if (o[i].type == 1 || o[i].type == 2) ev.push_back ({ std::min (total, at + o[i].offset), { (std::uint8_t) (o[i].type == 1 ? 0x90 : 0x80), (std::uint8_t) o[i].note, (std::uint8_t) (o[i].type == 1 ? std::max (1, (int) std::lround (o[i].velocity * 127)) : 64) } }); if (k < 256) break; n = 0; } };
            std::int64_t t = 0; while (t < total) { const int n = (int) std::min<std::int64_t> (4096, total - t); take (n, t); t += n; }
            p->midiEvent (3, 1, 0, 0, 0); take (1, total);
            if (ev.empty()) return {};
            std::vector<std::uint8_t> trk; auto var = [&] (std::uint32_t v) { std::uint8_t b[5]; int n = 0; b[n++] = v & 127; while (v >>= 7) b[n++] = (std::uint8_t) (128 | (v & 127)); while (n) trk.push_back (b[--n]); }; auto put = [&] (std::initializer_list<int> l) { for (int x : l) trk.push_back ((std::uint8_t) x); };
            const auto us = (std::uint32_t) std::llround (60.0e6 / B); put ({ 0, 0xff, 0x51, 3, (int) (us >> 16 & 255), (int) (us >> 8 & 255), (int) (us & 255) }); put ({ 0, 0xff, 0x58, 4, 4, 2, 24, 8 });
            std::uint32_t last = 0; auto tick = [&] (std::int64_t x) { return (std::uint32_t) std::llround ((double) x / rate * B / 60 * 960); };
            for (const auto& e : ev) { const auto k = tick (e.t); var (k - last); last = k; put ({ e.b[0], e.b[1], e.b[2] }); }
            const auto fin = tick (total); var (fin > last ? fin - last : 0); put ({ 0xff, 0x2f, 0 });
            std::vector<std::uint8_t> f = { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, 960 >> 8, 960 & 255, 'M','T','r','k' }; for (int sft : { 24, 16, 8, 0 }) f.push_back ((std::uint8_t) (trk.size() >> sft)); f.insert (f.end(), trk.begin(), trk.end()); return f;
        }
        // ---- message thread: new values in every lane that is not locked. amount 0..1
        static void randomise (Pattern& p, std::uint32_t seed, float amount)
        {
            for (std::uint32_t i = 0; i < 64; ++i)
            {
                auto r = [&] (std::uint32_t lane) { return md::hash01 (seed, i, 40 + lane); }; auto hit = [&] (std::uint32_t lane) { return ! (p.locks >> lane & 1) && md::hash01 (seed, i, 20 + lane) < amount; }; auto& s = p.step[i];
                if (hit (0)) { s.rest = r (0) < 0.2f; if (s.note >= 0) s.note = (std::int8_t) std::min (127, std::max (0, s.note + (int) (r (7) * 13) - 6)); } if (hit (1)) s.octave = (std::int8_t) (r (1) < 0.6f ? 0 : r (1) < 0.85f ? 1 : -1);
                if (hit (2)) s.velocity = (std::uint8_t) (45 + 80 * r (2)); if (hit (3)) s.length = (std::uint8_t) (30 + 130 * r (3) * r (3)); if (hit (4)) s.chance = (std::uint8_t) (r (4) < 0.7f ? 100 : 40 + 50 * r (8)); if (hit (5)) s.slide = r (5) < 0.18f; if (hit (6)) s.layer = 0;
            }
        }

    private:
        static constexpr int kIn = 512, kPend = 512, kSound = 256, kOut = 2048, kKeys = 128, kHeld = 128, kStq = 256; static constexpr std::int64_t kEver = (std::int64_t) 1 << 60, kNone = -kEver;
        struct In { std::int64_t t; int type, ch, a, b; };
        struct Pend { std::int64_t t, off; int ch, note, key, late, layer; float vel; bool arp; std::int64_t step; };     // a note on its way (strum, human); off kEver = until its key is lifted
        struct Sound { std::int64_t off; int ch, note, key, late; std::uint8_t mask; bool arp; std::int64_t step; };      // step: the arpeggiator's step it belongs to
        struct Key { bool used = false; int ch = 0, note = 0, n = 0, notes[7] = {}, late[7] = {}; float vel[7] = {}; std::int64_t down = 0; };
        struct Held { int note, ch; float vel; std::uint32_t order; int refs; };                                          // refs: keys that are down for it; 0 = latched
        struct Q { std::int64_t t; Out o; };
        struct Lay { bool on = false; int klo = 0, khi = 127, vlo = 1, vhi = 127; };

        // ---------------- settings and clock
        void readSettings (const State& s)
        {
            auto g = [&] (int c) { return s.get (glob (c)); };
            chordOn = g (uChordOn) > 0.5f; const bool a = g (uArpOn) > 0.5f, l = g (uLatch) > 0.5f;
            order = (int) g (uArpOrder); stepB = md::rateBeats ((int) g (uArpRate), (int) g (uArpFeel)); steps = std::min (64, std::max (1, (int) g (uArpSteps))); octs = std::min (4, std::max (1, (int) g (uArpOct))); gate = g (uArpGate) * 0.01f; swing = 2 * std::min (0.75f, std::max (0.5f, g (uArpSwing) * 0.01f)); rep = std::min (4, std::max (1, (int) g (uArpRepeat)));
            retrig = g (uRetrig) > 0.5f; hand = g (uStepOn) > 0.5f; strumMs = std::max (0.0f, g (uStrum)); strumDir = (int) g (uStrumDir); human = std::max (0.0f, g (uHuman)); routeHow = (int) g (uNotesTo); own = g (uTempoOwn) > 0.5f; ownBpm = std::min (300.0f, std::max (20.0f, g (uTempo))); nextBar = g (uNextBar) > 0.5f; chain = g (uChainOn) > 0.5f && s.chainLen > 0;
            stutOn = g (uStutOn) > 0.5f; stutAlways = g (uStutAlways) > 0.5f; stutNext = g (uStutNext) > 0.5f; { const int q = (int) g (uStutKey); if (q != stutKey) stOn = false; stutKey = q; } stGrid = md::rateBeats ((int) g (uStutGrid)); stLen = 4.0 * std::max (1, (int) g (uStutBars)); if (! stutOn) stOn = false;
            ownRanges = false; for (int i = 0; i < kLayers; ++i) { auto& q = lay[i]; auto y = [&] (int c) { return (int) s.get (layerS (i, c)); }; q.on = y (sRouteNotes) > 0 && y (sEngine) != eEmpty; q.klo = y (sKeyLo); q.khi = y (sKeyHi); q.vlo = y (sVelLo); q.vhi = y (sVelHi); ownRanges |= q.on && (q.klo > 0 || q.khi < 127); }
            if (a != arpWas)
            {
                arpWas = arpOn = a; endAll (now); nPend = 0; nHeld = 0; idle = true; curStep = -1;   // keys that are down go over to the arpeggiator; when it is switched off they are silent until pressed again
                if (a) { pedalsUp (now); for (auto& k : keys) if (k.used) toArp (k, now); }
            }
            if (l != latchWas) { latchWas = latch = l; if (! l && ! pedal) dropLatched(); }
            if (stepB != stepBWas || swing != swingWas) { stepBWas = stepB; swingWas = swing; if (! idle) { kNext = firstAt (arpBeat (now) - 1.0e-6); playedStep = kNone; if (retrig) origin = kNext; } }   // the grid itself changed: go on from the next step of the new one
        }
        static std::int64_t up (double x) { return (std::int64_t) std::ceil (x - 1.0e-4); }
        double beatAt (std::int64_t t) const { return anchorB + (double) (t - anchorS) * bpm / (60 * sr); }
        double hostAt (std::int64_t t) const { return hostAnchorB + (double) (t - hostAnchorS) * hostBpmWas / (60 * sr); }
        double arpBeat (std::int64_t t) const { return beatAt (t) - shift; }
        std::int64_t sampleOf (double beat) const { return anchorS + up ((beat - anchorB) * 60 * sr / bpm); }
        double stepBeat (std::int64_t k) const { const std::int64_t pair = k >= 0 ? k / 2 : -((1 - k) / 2); return ((double) (2 * pair) + (k - 2 * pair ? swing : 0.0)) * stepB; }
        std::int64_t stepSample (std::int64_t k) const { return sampleOf (stepBeat (k) + shift); }
        std::int64_t firstAt (double beat) const { std::int64_t k = (std::int64_t) std::floor (beat / stepB) - 2; while (stepBeat (k) < beat) ++k; return k; }   // the first step at or after a place
        void anchor (double beat) { anchorB = beat; anchorS = now; }
        double grace() const { return std::min (0.35 * stepB, 0.03 * bpm / 60); }     // a key up to 30 ms late still gets the step it was meant for

        void transport()
        {
            const double want = own ? (double) ownBpm : hostBpm;
            if (newT)
            {
                newT = false; const double off = std::fabs (hostPpq - hostAt (now)); const bool start = hostPlayNew && ! hostPlaying, stop = ! hostPlayNew && hostPlaying, jump = hostPlayNew && hostPlaying && off > 0.05;
                if (! hostPlayNew || start || off > 0.001) { hostAnchorB = hostPpq; hostAnchorS = now; hostBpmWas = hostBpm; if (hostPlayNew && ! own && ! start && ! jump) { bpm = hostBpm; anchor (hostPpq); } }   // under 0.001 beats the clock is right as it is, so the host's block size changes nothing
                else if (hostBpm != hostBpmWas) { const double at = hostAt (now); hostAnchorB = at; hostAnchorS = now; hostBpmWas = hostBpm; }
                hostPlaying = hostPlayNew;
                if (start || jump) { bpm = want; wasOwn = own; anchor (own ? hostPpq * want / hostBpm : hostPpq); relocate(); }
                else if (stop) { endArp (now); dropLatched(); counter = rotate = strumTurn = 0; if (nHeld > 0) freeStart (now); }
            }
            if (own != wasOwn || want != bpm)
            {
                const bool moved = own != wasOwn && hostPlaying; const double b = moved ? (own ? hostAt (now) * want / hostBpm : hostAt (now)) : beatAt (now); wasOwn = own; bpm = want; anchor (b); if (moved) relocate();
            }
        }
        void relocate()   // the clock has jumped: what sounds in the arpeggiator ends, and the next step is looked up again
        {
            endArp (now); counter = rotate = strumTurn = 0; shift = 0; lastBar = -1; playedStep = kNone; firstStep = true; stMust = true; if (stOn) stStart = std::floor (beatAt (now) + 1.0e-6);
            if (! idle) { kNext = firstAt (beatAt (now) - std::min (0.25 * stepB, 0.02 * bpm / 60)); origin = retrig ? kNext : 0; }
        }
        void freeStart (std::int64_t t) { shift = beatAt (t); kNext = origin = 0; playedStep = kNone; idle = false; firstStep = true; lastBar = -1; }

        // ---------------- notes out
        // Events leave in the order they were made, however few fit into a block: a late note-off still comes before the next note-on of its key. When it is nearly full, controllers give way first, then note-ons and the pedal going down.
        // The last places are kept: one note-off for every note that sounds, and one pedal-up for every channel whose pedal is down out there.
        void emit (std::int64_t t, const Out& o) { if (nOut < (o.type < 3 ? kOut : o.type == 3 ? kOut - kSound - 16 : kOut - kSound - 64 - 512)) outQ[(size_t) nOut++] = { t, o }; }
        void sendPedal (std::int64_t t, int ch, float v)
        {
            const std::uint32_t bit = 1u << ch; const bool down = v >= 0.5f, owed = ! down && (pedalOut & bit) != 0; if (nOut >= (owed ? kOut : kOut - kSound - 64)) return;
            outQ[(size_t) nOut++] = { t, { 4, ch, 64, v, 0, 255, false, 0 } }; pedalOut = down ? pedalOut | bit : pedalOut & ~bit;
        }
        void pedalsUp (std::int64_t t) { for (int ch = 1; ch <= 16; ++ch) if (pedalOut & (1u << ch)) sendPedal (t, ch, 0); }
        bool room() const { return nOut < kOut - kSound - 64 && nSound < kSound; }   // a note-on is only sent while there is room for every note-off
        void endOne (int i, std::int64_t t) { const Sound q = sound[(size_t) i]; for (int j = i; j + 1 < nSound; ++j) sound[(size_t) j] = sound[(size_t) j + 1]; --nSound; emit (t, { 2, q.ch, q.note, 0, 0, q.mask, false, 0 }); }
        void endDue (std::int64_t t) { for (int i = 0; i < nSound;) if (sound[(size_t) i].off <= t) endOne (i, t); else ++i; }
        void endAll (std::int64_t t) { while (nSound) endOne (0, t); }
        void dropPend (int i) { for (int j = i; j + 1 < nPend; ++j) pend[(size_t) j] = pend[(size_t) j + 1]; --nPend; }
        void endArp (std::int64_t t) { for (int i = 0; i < nSound;) if (sound[(size_t) i].arp) endOne (i, t); else ++i; for (int i = 0; i < nPend;) if (pend[(size_t) i].arp) dropPend (i); else ++i; }
        std::uint8_t route (int note, float vel, int only)
        {
            const int v = std::min (127, std::max (1, (int) std::lround (vel * 127))); if (only >= 0) return lay[only].on ? (std::uint8_t) (1 << only) : (std::uint8_t) 0;
            int list[8], n = 0; for (int l = 0; l < kLayers; ++l) if (lay[l].on) list[n++] = l; if (n == 0) return 0;
            auto hears = [&] (int l) { const auto& q = lay[l]; return note >= q.klo && note <= q.khi && v >= q.vlo && v <= q.vhi; };
            if (routeHow == 1 && ! ownRanges) { const int l = list[std::min (n - 1, std::max (0, (note - 36) * n / 61))]; return hears (l) ? (std::uint8_t) (1 << l) : (std::uint8_t) 0; }   // C1 to C6 in equal parts, unless a layer has key limits of its own: then those are the split
            std::uint8_t all = 0; int m = 0; for (int i = 0; i < n; ++i) if (hears (list[i])) { all |= (std::uint8_t) (1 << list[i]); list[m++] = list[i]; }
            if (m == 0 || routeHow < 2) return all;
            return (std::uint8_t) (1 << list[routeHow == 2 ? rotate++ % (std::uint32_t) m : md::hash (0x70c7eu, counter, 3) % (std::uint32_t) m]);
        }
        void play (std::int64_t t, const Pend& p, bool slide)
        {
            ++counter; if (p.note < 0 || p.note > 127) return; const std::uint8_t mask = route (p.note, p.vel, p.layer); if (mask == 0) return;
            for (int i = 0; i < nSound; ++i) if (sound[(size_t) i].note == p.note && sound[(size_t) i].ch == p.ch) { endOne (i, t); break; }
            if (! room()) return;
            sound[(size_t) nSound++] = { p.off, p.ch, p.note, p.key, p.late, mask, p.arp, p.step }; emit (t, { 1, p.ch, p.note, std::min (1.0f, std::max (1.0f / 127, p.vel)), 0, mask, slide, p.off >= kEver ? 0.0f : (float) (p.off - t) });
        }
        void playOrWait (std::int64_t t, const Pend& p, bool slide = false) { if (p.t <= t) play (t, p, slide); else if (nPend < kPend) pend[(size_t) nPend++] = p; }
        void duePending (std::int64_t t) { for (int i = 0; i < nPend;) if (pend[(size_t) i].t <= t) { const Pend p = pend[(size_t) i]; dropPend (i); play (t, p, false); } else ++i; }

        // ---------------- keys and chords
        void input (const State& s, const In& e, std::int64_t t)
        {
            const float v = (float) e.b / 127;
            switch (e.type)
            {
                case 1: case 2:
                    if (e.a < 0 || e.a > 127) return;
                    if (stutOn && e.a == stutKey)   // the stutter's key makes no note; lifting it still ends one that began before the stutter was switched on
                    {
                        runStutter (s, t); stOn = e.type == 1; if (stOn) { const double b = beatAt (t); stStart = stutNext ? std::ceil (b - 1.0e-6) : b; stMust = ! stutAlways; } else keyUp (e.ch, e.a, t); return;
                    }
                    if (e.type == 1) keyDown (s, e, t); else keyUp (e.ch, e.a, t); return;
                case 3: runStutter (s, t); allOff (t); emit (t, { 3, e.ch, 0, 0, 0, 255, false, 0 }); return;
                case 4:
                    if (e.a == 120 || e.a == 123) { runStutter (s, t); allOff (t); emit (t, { 3, e.ch, 0, 0, 0, 255, false, 0 }); return; }
                    if (e.a == 64) { pedal = e.b >= 64; if (arpOn) { if (! pedal && ! latch) dropLatched(); return; } sendPedal (t, e.ch, v); return; }   // with the arpeggiator the pedal holds the keys, not every note it plays
                    emit (t, { 4, e.ch, e.a, v, 0, 255, false, 0 }); return;
                case 5: emit (t, { 5, e.ch, 0, (float) (e.a - 8192) / 8192, 0, 255, false, 0 }); return;
                case 6: emit (t, { 6, e.ch, 0, (float) e.a / 127, 0, 255, false, 0 }); return;
                case 7: for (const auto& k : keys) { if (k.used && k.ch == e.ch && k.note == e.a) for (int i = 0; i < k.n; ++i) emit (t, { 7, e.ch, k.notes[i], v, 0, 255, false, 0 }); } return;   // to every note of the key's chord
                default: return;
            }
        }
        void allOff (std::int64_t t) { nPend = 0; endAll (t); for (auto& k : keys) k.used = false; nHeld = 0; idle = true; curStep = -1; pedal = stOn = false; pedalsUp (t); joinUntil = -1; }
        int humanLate (std::uint32_t a, std::uint32_t b) const { return human > 0 ? (int) std::lround (human * 0.001 * sr * md::hash01 (0x4a3bu, a, b)) : 0; }
        int strumLate (int i, int n, bool down) const { const float x = n > 1 ? (float) i / (float) (n - 1) : 0.0f; return strumDir == 3 ? 0 : (int) std::lround (strumMs * 0.001 * sr * (down ? 1 - x : x)); }   // the whole strum takes Strum ms

        void keyDown (const State& s, const In& e, std::int64_t t)
        {
            keyUp (e.ch, e.a, t); int slot = 0; while (slot < kKeys && keys[(size_t) slot].used) ++slot; if (slot == kKeys) return;
            auto& k = keys[(size_t) slot]; k = Key(); k.used = true; k.ch = e.ch; k.note = e.a; k.down = t; const float v = (float) e.b / 127; const std::uint32_t turn = strumTurn++;
            if (chordOn)
            {
                k.n = ply::chordOf (s, e.a, k.notes); const float tilt = s.get (glob (uTilt)) * 0.01f; const bool down = strumDir == 0 || (strumDir == 2 && (turn & 1));
                for (int i = 0; i < k.n; ++i) { const float x = k.n > 1 ? (float) i / (float) (k.n - 1) : 0.5f; k.vel[i] = std::min (1.0f, std::max (1.0f / 127, v * (1 + 0.7f * (tilt * (2 * x - 1) - std::fabs (tilt))))); k.late[i] = strumLate (i, k.n, down); }   // tilt: the far end gets quieter, the top is kept for +, the bottom for -
            }
            else { k.n = 1; k.notes[0] = e.a; k.vel[0] = v; }
            if (arpOn) { toArp (k, t); return; }
            for (int i = 0; i < k.n; ++i) { k.late[i] += humanLate (turn, (std::uint32_t) i); playOrWait (t, { t + k.late[i], kEver, k.ch, k.notes[i], slot, k.late[i], -1, k.vel[i], false, 0 }); }
        }
        void keyUp (int ch, int note, std::int64_t t)
        {
            for (int j = 0; j < kKeys; ++j)
            {
                auto& k = keys[(size_t) j]; if (! k.used || k.ch != ch || k.note != note) continue; const Key old = k; k.used = false;
                for (int i = 0; i < nPend; ++i) { auto& p = pend[(size_t) i]; if (p.key == j && ! p.arp) { p.key = -1; p.off = p.t + std::max<std::int64_t> (1, t - old.down); } }   // notes still to come sound as long as the key was held
                for (int i = 0; i < nSound;)
                {
                    auto& q = sound[(size_t) i]; if (q.arp || q.key != j) { ++i; continue; }
                    int heir = -1; for (int m = 0; m < kKeys && heir < 0; ++m) { const auto& o = keys[(size_t) m]; if (o.used && o.ch == ch) for (int c = 0; c < o.n; ++c) if (o.notes[c] == q.note) heir = m; }
                    if (heir >= 0) { q.key = heir; ++i; } else if (q.late > 0) { q.off = t + q.late; q.key = -1; ++i; } else endOne (i, t);   // another key's chord still holds it; or: a strummed note ends as late as it began
                }
                if (arpOn) fromArp (old);
            }
        }

        // ---------------- the arpeggiator
        void toArp (const Key& k, std::int64_t t)
        {
            bool down = false; for (int i = 0; i < nHeld; ++i) down |= held[(size_t) i].refs > 0; const bool fresh = ! down; if (fresh) nHeld = 0;   // latched notes give way to a new chord
            const std::uint32_t o = ++orderNo;
            for (int i = 0; i < k.n; ++i)
            {
                int j = 0; while (j < nHeld && held[(size_t) j].note < k.notes[i]) ++j;
                if (j < nHeld && held[(size_t) j].note == k.notes[i]) { ++held[(size_t) j].refs; held[(size_t) j].vel = k.vel[i]; continue; }
                if (nHeld >= kHeld) continue; for (int m = nHeld++; m > j; --m) held[(size_t) m] = held[(size_t) m - 1]; held[(size_t) j] = { k.notes[i], k.ch, k.vel[i], o * 8 + (std::uint32_t) i, 1 };
            }
            if (nHeld == 0) return;
            if (idle || (fresh && retrig))
            {
                if (! hostPlaying) freeStart (t);
                else { shift = 0; auto k0 = firstAt (beatAt (t) - grace()); if (k0 <= playedStep) k0 = playedStep + 1; kNext = k0; origin = retrig ? k0 : 0; idle = false; firstStep = true; lastBar = -1; }
            }
            else if (order == 5 && t < joinUntil) for (int c = 0; c < octs; ++c) for (int i = 0; i < k.n; ++i) play (t, { t, std::max (t + 1, arpOff), k.ch, k.notes[i] + 12 * c, -1, 0, arpLayer, std::min (1.0f, k.vel[i] * joinVel), true, playedStep }, false);   // the rest of a chord whose keys fall a few ms apart
        }
        void fromArp (const Key& k) { for (int i = 0; i < k.n; ++i) for (int j = 0; j < nHeld; ++j) if (held[(size_t) j].note == k.notes[i]) { if (held[(size_t) j].refs > 0) --held[(size_t) j].refs; break; } if (! latch && ! pedal) dropLatched(); }
        void dropLatched() { int n = 0; for (int i = 0; i < nHeld; ++i) if (held[(size_t) i].refs > 0) held[(size_t) n++] = held[(size_t) i]; nHeld = n; if (n == 0) { idle = true; curStep = -1; joinUntil = -1; } }   // what sounds ends with its gate

        static int laneLen (const Pattern& p, int lane, int steps) { return std::max (1, std::min (steps, (int) p.laneLen[(size_t) lane])); }
        void step (const State& s, std::int64_t t)
        {
            const std::int64_t k = kNext++; playedStep = k; const double b = stepBeat (k); const auto bar = (std::int64_t) std::floor (b / 4 + 1.0e-9); std::int64_t base = origin;
            if (chain)
            {
                const double slotB = stepB * steps * rep; const auto c = (std::int64_t) std::floor (b / slotB + 1.0e-9); curChain = (int) (((c % s.chainLen) + s.chainLen) % s.chainLen); curPat = std::min (7, std::max (0, (int) s.chain[(size_t) std::min (kChain - 1, curChain)])); base = std::max (base, firstAt ((double) c * slotB - 1.0e-6));
            }
            else { curChain = 0; if (firstStep || ! nextBar || bar != lastBar) curPat = std::min (7, std::max (0, (int) s.get (glob (uPattern)))); }
            lastBar = bar; firstStep = false;

            const auto& p = s.pattern[(size_t) curPat]; const std::int64_t rel = std::max<std::int64_t> (0, k - base) / rep; auto at = [&] (int lane) -> const ArpStep& { return p.step[(size_t) (rel % laneLen (p, lane, steps))]; };
            curStep = (int) (rel % steps); joinUntil = -1; const ArpStep& n0 = at (0); const bool byHand = hand && n0.note >= 0; const float len = std::min (2.0f, (float) at (3).length * 0.01f) * gate; const auto id = (std::uint32_t) (k - base);
            if (nHeld == 0 || (hand && n0.rest) || len <= 0 || (at (4).chance < 100 && md::hash01 (0xc4a9ceu, id, (std::uint32_t) curPat) * 100 >= (float) at (4).chance)) return;
            const bool slide = at (5).slide; const int oct = 12 * at (1).octave; const float vs = (float) at (2).velocity * 0.01f; arpLayer = std::min (8, (int) at (6).layer) - 1;
            const std::int64_t dur = std::max<std::int64_t> (1, std::llround ((stepBeat (k + 1) - b) * 60 * sr / bpm * len)); arpOff = t + dur;
            {   // a slide needs the note before it to last until it comes
                const std::int64_t r2 = std::max<std::int64_t> (0, k + 1 - base) / rep; auto nx = [&] (int lane) -> const ArpStep& { return p.step[(size_t) (r2 % laneLen (p, lane, steps))]; };
                if (nx (5).slide && nx (3).length > 0 && ! (hand && nx (0).rest)) arpOff = std::max (arpOff, stepSample (k + 1) + 1);
            }

            Pend* nt = work; int n = 0; auto add = [&] (int note, const Held& h) { if (n < kWork) nt[n++] = { t, arpOff, h.ch, note, -1, 0, arpLayer, std::min (1.0f, h.vel * vs), true, k }; };
            if (byHand) add (n0.note + held[0].note - 60 + oct, held[0]);
            else
            {
                const int m = nHeld * octs; auto pick = [&] (int i) { const auto& h = held[(size_t) (order == 3 ? byOrder (i % nHeld) : i % nHeld)]; add (h.note + 12 * (i / nHeld) + oct, h); };
                if (order == 5) for (int i = 0; i < m; ++i) pick (i);
                else
                {
                    // how many steps before this one followed the order: worked out, not counted, so that a jump lands on the same note
                    const int nl = laneLen (p, 0, steps), part = (int) (rel % nl); std::int64_t c = 0, whole = 0; for (int i = 0; i < nl; ++i) { const auto& q = p.step[(size_t) i]; if (! hand || (! q.rest && q.note < 0)) { ++whole; if (i < part) ++c; } } c += whole * (rel / nl);
                    int i = (int) (c % m); if (order == 1) i = m - 1 - i; else if (order == 2 && m > 1) { i = (int) (c % (2 * m - 2)); if (i >= m) i = 2 * m - 2 - i; } else if (order == 4) i = (int) (md::hash (0xa49u, (std::uint32_t) c, 11) % (std::uint32_t) m); pick (i);
                }
            }
            bool any = false; for (int j = 0; j < nSound; ++j) any |= sound[(size_t) j].arp;
            if (! slide) endArp (t);
            else for (int i = 0; i < n; ++i) for (int j = 0; j < nSound; ++j)
                { auto& q = sound[(size_t) j]; if (q.arp && q.note == nt[i].note && q.ch == nt[i].ch) { q.off = arpOff; q.step = k; nt[i].note = -1; } }   // the same key and a slide: it simply goes on
            for (int i = 0; i < n; ++i)
            {
                if (nt[i].note < 0) continue;
                if (! slide) nt[i].t = t + std::min<std::int64_t> (dur / 2, (order == 5 && chordOn ? strumLate (i, n, strumDir == 0 || (strumDir == 2 && (id & 1))) : 0) + humanLate (id, 100 + (std::uint32_t) i));
                playOrWait (t, nt[i], slide && any);
            }
            if (slide) for (int j = 0; j < nSound;) { if (sound[(size_t) j].arp && sound[(size_t) j].step != k) endOne (j, t); else ++j; }   // legato: the old note ends just after the new one began
            joinUntil = t + (std::int64_t) (0.03 * sr); joinVel = vs;
        }
        int byOrder (int r) const { for (int i = 0; i < nHeld; ++i) { int c = 0; for (int j = 0; j < nHeld; ++j) c += held[(size_t) j].order < held[(size_t) i].order; if (c == r) return i; } return 0; }

        // ---------------- the stutter: from stCur up to `to` with the state as it is
        void runStutter (const State& s, std::int64_t to)
        {
            stCur = std::max (stCur, blockStart); const bool on = stutOn && (stutAlways || stOn); const double from = stutAlways ? 0.0 : stStart;
            if (! on) { if (stBlock >= 0) say ({ (int) (stCur - blockStart), -1, -1, 0, 0, 0, 0 }, 0); stBlock = -1; stPos = -1; stCur = to; return; }
            const auto grid = (std::int64_t) std::llround (stLen / stGrid); const double spb = 60 * sr / bpm, hair = 2.0e-4 / spb;   // hair: rounding, far under a sample
            while (stCur < to)
            {
                const double pos = beatAt (stCur) - from; if (pos < -hair) { if (stBlock >= 0) say ({ (int) (stCur - blockStart), -1, -1, 0, 0, 0, 0 }, 0); stBlock = -1; stPos = -1; stCur = std::min (to, std::max (stCur + 1, sampleOf (from))); continue; }
                const auto g = (std::int64_t) std::floor ((pos + hair) / stGrid), cycle = g / std::max<std::int64_t> (1, grid); const int in1 = grid > 0 ? (int) (g % grid) : 0; int best = -1;
                for (int i = 0; i < std::min ((int) kStutters, s.nStutter); ++i) { const auto& q = s.stutter[(size_t) i]; if (q.lane >= 0 && q.lane < 5 && in1 >= q.start && in1 < q.start + q.len && (best < 0 || q.lane < s.stutter[(size_t) best].lane)) best = i; }
                if (stMust || best != stBlock || (best >= 0 && cycle != stCycle))
                {
                    if (best < 0) { if (stBlock >= 0 || stMust) say ({ (int) (stCur - blockStart), -1, -1, 0, 0, 0, 0 }, cycle); }
                    else { const auto& q = s.stutter[(size_t) best]; const double b0 = ((double) (cycle * grid) + q.start) * stGrid; say ({ (int) (stCur - blockStart), q.lane, best, q.arg, (float) std::max (0.0, (pos - b0) * spb), (float) (std::min<std::int64_t> (q.len, grid - q.start) * stGrid * spb), (float) (stGrid * spb) }, cycle); }
                    stBlock = best; stMust = false;
                }
                stPos = (float) md::frac (pos / stLen); stCur = std::min (to, std::max (stCur + 1, sampleOf (from + (double) (g + 1) * stGrid)));
            }
        }
        void say (const Stut& q, std::int64_t cycle) { stCycle = cycle; if (nStut < kStq) stq[(size_t) nStut++] = q; }

        static constexpr int kWork = kHeld * 4;
        double sr = 48000, bpm = 120, anchorB = 0, hostBpm = 120, hostBpmWas = 120, hostPpq = 0, hostAnchorB = 0, shift = 0, stepB = 0.5, stepBWas = -1, swing = 1, swingWas = 1, stStart = 0, stGrid = 0.25, stLen = 8;
        std::int64_t now = 0, cur = 0, blockStart = 0, anchorS = 0, hostAnchorS = 0, kNext = 0, origin = 0, playedStep = kNone, lastBar = -1, arpOff = 0, joinUntil = -1, stCur = 0, stCycle = 0;
        int nIn = 0, nPend = 0, nSound = 0, nOut = 0, nStut = 0, nHeld = 0, order = 0, steps = 16, octs = 1, rep = 1, strumDir = 1, routeHow = 0, stutKey = 24, arpLayer = -1, curStep = -1, curPat = 0, curChain = 0, stBlock = -1; std::uint32_t counter = 0, rotate = 0, strumTurn = 0, orderNo = 0, pedalOut = 0;   // pedalOut: a bit for every channel whose pedal was sent down and not up yet
        float gate = 0.8f, strumMs = 0, human = 0, ownBpm = 120, joinVel = 1, stPos = -1;
        bool hostPlaying = false, hostPlayNew = false, newT = false, own = false, wasOwn = false, overflow = false, arpOn = false, arpWas = false, chordOn = false, latch = false, latchWas = false, retrig = true, hand = false, nextBar = true, chain = false, pedal = false, idle = true, firstStep = true, ownRanges = false, stutOn = false, stutAlways = false, stutNext = true, stOn = false, stMust = false;
        std::array<In, kIn> in; std::array<Pend, kPend> pend; std::array<Sound, kSound> sound; std::array<Q, kOut> outQ; std::array<Key, kKeys> keys; std::array<Held, kHeld> held; std::array<Stut, kStq> stq; Pend work[kWork]; Lay lay[kLayers];
    };
}
