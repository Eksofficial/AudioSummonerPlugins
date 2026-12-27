#pragma once

// Acolyte's engine: a phrase player that sends MIDI to Cabal (or any instrument after it on the track). Plain C++, no JUCE.
// One style per Cabal preset type. A style writes one phrase at a time (notes and the mod wheel, in seconds) from a seeded
// generator, so the same seed and settings play the same thing again. Sound effects are timed in seconds (their lengths
// follow the holds Cabal's presets were made with); Pads, Basses and Keys are timed in beats. Audio passes through.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "AcolyteParams.h"
#include "AcolyteMelodies.h"
#include <algorithm>
#include <cmath>

namespace aco
{
    class Dsp
    {
    public:
        struct Shown { float age = 0, len = 0; int note = 0, vel = 0; };   // for the window: seconds ago, seconds long
        struct View { Shown n[48]; int count = 0; int style = 0; int melody = 0; bool playing = false; int lastNote = -1; int held = 0; float bpm = 100; };

        static constexpr int kMaxOut = 512;

        void prepare (double rate) { sr = rate > 1000.0 ? rate : 48000.0; reset(); }
        void reset()
        {
            rng.seed (seed);
            nEv = 0; nOut = 0; blockPos = 0; now = 0; phraseStart = phraseEnd = 0; phrase = 0;
            running = oneShot = false; wheelSent = 0;
            beatPos = lastPpq = 0.0; hostRan = jumped = false;
            for (auto& h : held) h = 0;
            nShown = 0; showAt = 0;
        }
        void regenerate (unsigned s) { seed = s ? s : 1u; rng.seed (seed); }
        void setOutput (sk::OutMode, double) {}
        int getLatencySamples() const { return 0; }
        void command (int c) { if (c == 0) oneShotWanted = true; }
        void setTransport (double bpm, double ppq, bool playing)
        {
            // a loop or a locate (a host that gives no position says the same one every block: that is not a jump)
            if (playing && hostRan && ppq != lastPpq && std::abs (ppq - beatPos) > 0.05) jumped = true;
            hostBpm = bpm; hostPlaying = hostRan = playing; beatPos = lastPpq = ppq;
        }

        void setParams (const float* v)
        {
            const int st = std::clamp ((int) std::lround (v[pStyle]), 0, kNumStyles - 1);
            if (st != style) { style = st; styleChanged = true; }
            const int mel = std::clamp ((int) std::lround (v[pMelody]), 0, kMelodies);
            if (mel != melodySet) { melodySet = mel; styleChanged = true; }
            play = v[pPlay] > 0.5f;
            if (v[pFollow] > 0.5f && ! follow) jumped = true;   // switched on while playing: get in step
            follow = v[pFollow] > 0.5f;
            key = (int) std::lround (v[pKey]);
            scale = std::clamp ((int) std::lround (v[pScale]), 0, kNumScales - 1);
            octave = (int) std::lround (v[pOctave]);
            tempo = v[pTempo];
            space = v[pSpace] / 100.0;
            length = v[pLength] / 100.0;
            strength = (int) std::lround (v[pStrength]);
            vary = v[pVary] / 100.0;
            wheelDepth = v[pWheel] / 100.0;
        }

        void process (double l, double r, double* out8) { for (int c = 0; c < 8; ++c) out8[c] = 0.0; out8[0] = l; out8[1] = r; tick(); }
        void processMulti (const double* in, int numIn, double* out8) { for (int c = 0; c < 8; ++c) out8[c] = c < numIn ? in[c] : 0.0; tick(); }

        // the block's MIDI, then start counting the next block: fn (sample offset, status byte, data 1, data 2)
        template <class Fn> void takeMidi (Fn&& fn)
        {
            for (int i = 0; i < nOut; ++i) fn (out[i].at, out[i].status, out[i].d1, out[i].d2);
            nOut = 0; blockPos = 0;
        }

        void fillView (View& v) const
        {
            v.style = style; v.melody = melodySet < kMelodies ? melodySet : melodyNow; v.playing = running || oneShot; v.bpm = (float) bpm(); v.lastNote = lastNote;
            v.held = 0; for (auto h : held) if (h > 0) ++v.held;
            v.count = 0;
            for (int i = 0; i < nShown; ++i)
            {
                const auto& s = shown[i];
                const double age = (double) (now - s.on) / sr;
                if (age > 12.0 && s.off <= now) continue;
                v.n[v.count++] = { (float) age, (float) ((double) (std::min (now, s.off) - s.on) / sr), s.note, s.vel };
            }
        }

    private:
        struct Ev { long long at; int type, note, val; };          // type: 0 off, 1 on, 2 wheel
        struct Out { int at, status, d1, d2; };
        struct Note { long long on, off; int note, vel; };
        static constexpr int kMaxEv = 256, kShown = 48;

        double bpm() const { return follow ? hostBpm : (double) tempo; }
        double beat() const { return 60.0 / std::max (20.0, bpm()); }

        void send (int status, int d1, int d2) { if (nOut < kMaxOut) out[nOut++] = { blockPos, status, d1, d2 }; }
        void noteOff (int n)
        {
            if (held[n] <= 0) return;
            held[n] = 0; send (0x80, n, 0);
            for (int i = 0; i < nShown; ++i) if (shown[i].note == n && shown[i].off > now) shown[i].off = now;
        }
        void release()
        {
            for (int n = 0; n < 128; ++n) noteOff (n);
            if (wheelSent != 0) { send (0xb0, 1, 0); wheelSent = 0; }
            nEv = 0;
        }

        void tick()
        {
            const bool want = play && (! follow || hostPlaying);
            if (styleChanged) { styleChanged = false; release(); phrase = 0; phraseEnd = now + toBar(); }
            if (want && ! running) { release(); rng.seed (seed); phrase = 0; phraseEnd = now + toBar(); running = true; oneShot = false; }
            else if (want && jumped && lined()) { release(); rng.seed (seed); phrase = 0; phraseEnd = now + toBar(); }   // the song moved: in step with it again
            jumped = false;
            if (! want && running) { running = false; release(); }
            if (oneShotWanted) { oneShotWanted = false; if (! running) { release(); write(); oneShot = true; } }
            if (running && now >= phraseEnd) write();
            if (oneShot && nEv == 0 && now >= phraseEnd) oneShot = false;

            // everything due now: offs first, so a repeated key is struck again
            for (int pass = 0; pass < 2; ++pass)
                for (int i = 0; i < nEv; )
                {
                    const Ev e = ev[i];
                    if (e.at > now || (pass == 0) != (e.type == 0)) { ++i; continue; }
                    ev[i] = ev[--nEv];
                    if (e.type == 0) { if (held[e.note] > 0 && --held[e.note] == 0) { held[e.note] = 1; noteOff (e.note); } }
                    else if (e.type == 2) { if (e.val != wheelSent) { wheelSent = e.val; send (0xb0, 1, e.val); } }
                    else
                    {
                        const int count = held[e.note];
                        if (count > 0) send (0x80, e.note, 0);
                        send (0x90, e.note, e.val);
                        held[e.note] = count + 1;          // the last of the overlapping offs ends the key
                        lastNote = e.note;
                        shown[showAt] = { now, now + (long long) 1e15, e.note, e.val };
                        showAt = (showAt + 1) % kShown; nShown = std::min (kShown, nShown + 1);
                    }
                }
            ++now; ++blockPos;
            if (hostPlaying) beatPos += std::max (20.0, hostBpm) / (60.0 * sr);
        }

        // Follow Host: Pads, Basses and Keys keep to the host's bars (four beats to a bar: no time signature reaches the engine)
        bool lined() const { return follow && hostPlaying && (style == sPads || style == sBasses || style == sKeys); }
        long long toBar() const
        {
            if (! lined()) return 0;
            const double into = beatPos - 4.0 * std::floor (beatPos / 4.0);
            return into < 0.05 || into > 3.95 ? 0 : (long long) std::llround ((4.0 - into) * beat() * sr);
        }

        //======================================================================
        // writing a phrase
        void add (double at, int type, int note, int val) { if (nEv < kMaxEv) ev[nEv++] = { phraseStart + (long long) (at * sr), type, note, val }; }
        // a note: at and dur in seconds from the phrase's start; vel as a share of Strength
        void note (double at, double dur, int n, double vel = 1.0)
        {
            n = std::clamp (n, 0, 127);
            at = std::max (0.0, at + rng.bip() * 0.012 * vary);
            dur = std::max (0.02, dur * length);
            const int v = std::clamp ((int) std::lround (strength * vel * (1.0 + rng.bip() * 0.25 * vary)), 1, 127);
            add (at, 1, n, v);
            add (at + dur, 0, n, 0);
        }
        // the wheel rises to its depth and falls back over len seconds (a style's own share of the Wheel setting)
        void swell (double len, double share)
        {
            const int top = (int) std::lround (127.0 * wheelDepth * share);
            if (top <= 0) { add (0.0, 2, 0, 0); return; }
            const int steps = 24;
            for (int i = 0; i <= steps; ++i)
            {
                const double x = (double) i / steps;
                add (x * len, 2, 0, (int) std::lround (top * std::sin (3.14159265 * x)));
            }
        }
        // degree of the scale (0 = the key, negative goes down) as a MIDI note, around C3 = 60 plus the octave setting
        int deg (int d, int shift = 0) const
        {
            const int len = kScaleLen[scale];
            const int o = d >= 0 ? d / len : -((-d + len - 1) / len);
            return 60 + key + 12 * (octave + o + shift) + kScales[scale][d - o * len];
        }
        // a wandering step of up to `wide` scale degrees, as wide as Vary says
        int wander (int wide) { return vary <= 0.0 ? 0 : (int) std::lround (rng.bip() * wide * vary); }

        void write()
        {
            phraseStart = now;
            int k = phrase++;
            melodyNow = melodySet < kMelodies ? melodySet : 0;
            if (melodySet == kMelodies)
            {   // Cycle: each melody once through (its own phrases, four of melody 1), then the next
                int round = 4;
                for (const auto& m : kMelody[style]) round += m.count;
                int at = k % round;
                if (at >= 4) { at -= 4; melodyNow = 1; while (at >= kMelody[style][melodyNow - 1].count) { at -= kMelody[style][melodyNow - 1].count; ++melodyNow; } }
                k = at;
            }
            const double b = beat();
            double len = 2.0;           // seconds to the next phrase, before Space
            bool musical = false;
            if (style != sDrones && style != sPads && style != sTextures && style != sMachines && style != sBasses && style != sKeys && wheelSent != 0) add (0.0, 2, 0, 0);

            if (melodyNow > 0)
            {
                const Melody& m = kMelody[style][melodyNow - 1];
                const MPhrase& ph = m.p[k % m.count];
                musical = style == sPads || style == sBasses || style == sKeys;
                const double unit = musical ? b : 1.0;
                const int shift = style == sTextures || style == sDrones || style == sBasses ? -1 : (style == sInterface ? 1 : 0);
                // Variation now and then moves a whole phrase, keeping its intervals
                const int move = rng.chance (0.5 * vary) ? wander (2) : 0;
                for (const auto& x : ph.n)
                {
                    if (x.dur <= 0.0f) break;
                    note (x.at * unit, x.dur * unit, deg (x.deg + move, shift), x.vel);
                }
                if (ph.swell > 0.0f) swell (ph.len * unit, ph.swell);
                else if (wheelSent != 0) add (0.0, 2, 0, 0);
                len = ph.len * unit;
            }
            else switch (style)
            {
                case sImpacts:
                {
                    static const int walk[8] = { 0, -3, 0, -7, 2, 0, -4, 4 };
                    const int n = deg (walk[k % 8] + wander (2));
                    if (k % 4 == 3) { note (0.0, 0.2, n, 0.6); note (0.32, 0.4, n, 1.15); }
                    else note (0.0, 0.3, n, k % 2 ? 0.85 : 1.1);
                    len = 2.8;
                    break;
                }
                case sWhooshes:
                {
                    const int n = deg (wander (4) + (k % 3 == 2 ? 3 : 0));
                    note (0.0, 0.2, n, 0.9);
                    if (k % 4 == 1) note (0.45, 0.2, deg (4 + wander (2)), 1.0);
                    if (k % 4 == 3) { note (0.3, 0.2, deg (2), 0.8); note (0.6, 0.2, deg (-3), 1.1); }
                    len = 2.2;
                    break;
                }
                case sCreatures:
                {
                    if (k % 3 == 0) { note (0.0, 3.0, deg (wander (2)), 0.9); len = 4.6; }
                    else if (k % 3 == 1) { note (0.0, 0.7, deg (-3 + wander (2)), 1.1); note (1.1, 1.4, deg (-4), 0.9); len = 3.8; }
                    else { for (int i = 0; i < 3; ++i) note (0.38 * i, 0.22, deg (2 - i + wander (1)), 0.75 + 0.2 * i); len = 2.6; }
                    break;
                }
                case sMachines:
                {
                    if (k % 3 == 2) { note (0.0, 0.3, deg (-7), 1.0); note (0.55, 0.3, deg (-7), 1.1); note (1.3, 1.6, deg (-4), 0.9); len = 4.0; }
                    else { note (0.0, 4.2, deg (-7 + (k % 3 == 1 ? 3 : 0) + wander (1)), 0.95); len = 5.4; swell (4.2, 0.5); }
                    break;
                }
                case sWeapons:
                {
                    if (k % 4 == 3) { for (int i = 0; i < 6; ++i) note (0.11 * i, 0.07, deg (0), 0.95); len = 2.4; }
                    else if (k % 4 == 1) { note (0.0, 0.25, deg (wander (2)), 1.1); len = 1.8; }
                    else { note (0.0, 0.15, deg (2 + wander (1)), 0.75); note (0.45, 0.15, deg (1), 0.85); note (1.05, 0.5, deg (-3 + wander (1)), 1.25); len = 2.8; }
                    break;
                }
                case sMagic:
                {
                    const int root = wander (3), n = 3 + rng.below (3);
                    const double step = k % 2 ? 0.13 : 0.2;
                    for (int i = 0; i < n; ++i) note (step * i, step * 1.6, deg (root + 2 * i), 0.6 + 0.08 * i);
                    note (step * n, 1.6, deg (root + 2 * n), 1.0);
                    len = 3.6;
                    break;
                }
                case sAmbiences:
                {
                    static const int roots[4] = { 0, -2, 3, -3 };
                    const int r = roots[k % 4];
                    note (0.0, 8.0, deg (r), 0.8);
                    if (k % 2) note (2.5, 5.0, deg (r + 4 + wander (1)), 0.55);
                    len = 8.6;
                    break;
                }
                case sInterface:
                {
                    switch (k % 4)
                    {
                        case 0: for (int i = 0; i < 4; ++i) note (0.16 * i, 0.05, deg (i, 1), 0.7); break;   // moving down a menu
                        case 1: note (0.0, 0.08, deg (0, 1), 0.9); note (0.11, 0.25, deg (4, 1), 1.0); break;  // confirm
                        case 2: note (0.0, 0.05, deg (wander (4), 1), 0.7); break;                             // one tick
                        default: note (0.0, 0.08, deg (2, 1), 0.85); note (0.11, 0.25, deg (-2, 1), 0.8);      // back
                    }
                    len = 1.5;
                    break;
                }
                case sRisers:
                {
                    const int n = deg (wander (3));
                    note (0.0, 4.0, n, 0.9);
                    if (k % 3 == 2) note (1.5, 2.5, n + 12, 0.8);
                    len = 5.6;
                    break;
                }
                case sTextures:
                {
                    static const int roots[4] = { 0, 2, -2, 1 };
                    const int r = roots[k % 4];
                    note (0.0, 7.5, deg (r, -1), 0.75);
                    note (1.8, 5.5, deg (r + 1 + rng.below (2)), 0.55);
                    swell (7.5, 0.6);
                    len = 8.2;
                    break;
                }
                case sDrones:
                {
                    static const int roots[3] = { 0, -2, -3 };
                    const int r = roots[k % 3];
                    note (0.0, 12.0, deg (r, -1), 0.85);
                    note (4.0, 7.5, deg (r + 4, -1), 0.65);
                    swell (12.0, 1.0);
                    len = 12.6;
                    break;
                }
                case sPads:
                {
                    static const int chords[8] = { 0, 5, 2, 6, 0, 3, 5, 4 };
                    const int r = chords[k % 8] > 3 ? chords[k % 8] - 7 : chords[k % 8];   // keep the chords close together
                    for (int i = 0; i < 3; ++i) note (0.02 * i, 8.15 * b, deg (r + 2 * i), 0.75 - 0.05 * i);
                    note (0.0, 8.15 * b, deg (r, -1), 0.7);
                    if (rng.chance (0.5 * vary)) note (4.0 * b, 4.0 * b, deg (r + 6 + rng.below (3)), 0.5);
                    swell (8.0 * b, 0.8);
                    len = 8.0 * b; musical = true;
                    break;
                }
                case sBasses:
                {
                    // one bar in eighths; the root moves every bar, the figure stays
                    static const int roots[4] = { 0, 0, -2, -3 };
                    static const int fig[8] = { 0, -99, 0, 7, -99, 4, 2, -99 };
                    const int r = roots[k % 4];
                    for (int i = 0; i < 8; ++i)
                    {
                        int d = fig[i];
                        if (rng.chance (0.25 * vary)) d = d == -99 ? 0 : (rng.chance (0.5) ? -99 : d + rng.below (3) - 1);
                        if (d == -99) continue;
                        note (0.5 * b * i, 0.5 * b * (i == 0 ? 1.4 : 0.8), deg (r + d, -1), i == 0 ? 1.1 : 0.85);
                    }
                    add (0.0, 2, 0, (int) std::lround (127.0 * wheelDepth * 0.25 * (k % 4) / 3.0));
                    len = 4.0 * b; musical = true;
                    break;
                }
                default:   // keys and plucks: a broken chord in eighths, a struck chord to close every fourth bar
                {
                    static const int chords[4] = { 0, -2, -4, -3 };
                    static const int shape[8] = { 0, 2, 4, 7, 9, 7, 4, 2 };
                    const int r = chords[k % 4];
                    if (k % 4 == 3) { for (int i = 0; i < 4; ++i) note (0.012 * i, 3.0 * b, deg (r + 2 * i), 0.85); }
                    else for (int i = 0; i < 8; ++i)
                    {
                        if (rng.chance (0.15 * vary)) continue;
                        note (0.5 * b * i, 0.7 * b, deg (r + shape[i]), i % 4 == 0 ? 1.0 : 0.75);
                    }
                    len = 4.0 * b; musical = true;
                    break;
                }
            }
            // Space stretches the time between phrases; musical styles stay in time
            const double s = musical ? 1.0 : space;
            phraseEnd = phraseStart + std::max (1LL, (long long) (len * s * sr));
            if (lined())
            {   // end on the beat grid, so that rounding and small tempo moves do not add up
                const double end = beatPos + (double) (phraseEnd - now) / (beat() * sr), grid = std::round (end * 4.0) / 4.0;
                if (std::abs (grid - end) < 0.1) phraseEnd = now + std::max (1LL, (long long) std::llround ((grid - beatPos) * beat() * sr));
            }
        }

        double sr = 48000.0, hostBpm = 120.0, space = 1.0, length = 1.0, vary = 0.3, wheelDepth = 0.6;
        float tempo = 100.0f;
        int style = 0, melodySet = 0, melodyNow = 0, key = 0, scale = 0, octave = 0, strength = 100;
        bool play = false, follow = false, hostPlaying = false, running = false, oneShot = false, oneShotWanted = false, styleChanged = false;
        unsigned seed = 1;
        sk::Rng rng;
        long long now = 0, phraseStart = 0, phraseEnd = 0;
        double beatPos = 0.0, lastPpq = 0.0;                    // the host's position in beats at the sample being made, and as last told
        bool hostRan = false, jumped = false;
        int phrase = 0, blockPos = 0, wheelSent = 0, lastNote = -1;
        Ev ev[kMaxEv] {}; int nEv = 0;
        Out out[kMaxOut] {}; int nOut = 0;
        int held[128] {};
        Note shown[kShown] {}; int nShown = 0, showAt = 0;
    };
}
