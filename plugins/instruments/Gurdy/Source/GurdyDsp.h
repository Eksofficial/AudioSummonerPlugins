#pragma once

// Gurdy's kit engine: GurdyEngine.h (the prototype's engine, ported and fixed) behind the Summoner Kit's Dsp contract.
//  - The engine renders 32 samples at a time, like the prototype; process() hands them out one by one. Notes, pads and
//    punch-ins start at the next 32-sample block (under 1 ms at 44.1 kHz and up), as in the prototype. Pattern steps do
//    not wait for a block: the block is split where a step falls, so a step lands within a sample of its time, on the
//    host's clock (counted in samples since the host's block began) and in free run, whatever the host's block size.
//  - Four patterns (A to D) and a chain; a pattern chosen while playing takes over at the next bar. On the host's clock
//    the chain follows the bar number (loops and jumps land on the right pattern); in free run it moves on every bar.
//  - MIDI: channel 10 plays the kit (note 36 up: the twelve pads, repeating every octave; the General MIDI notes 32 to
//    35 below them), notes 24 to 31 hold the eight punch-ins and notes 12 to 15 choose pattern A to D (at the next bar
//    while playing). Every other channel plays the chosen instrument chromatically, with pitch bend, the mod wheel and
//    the sustain pedal. All Notes Off releases; All Sound Off (CC 120, told apart by GurdyProcessor) fades all out.
//  - Record writes pads and MIDI notes into the playing pattern, on the nearest step (drums into their rows, melody
//    notes as the nearest degree of the mode); a hard hit (velocity 112 and up) is an accent.
//  - The patterns are engine state of their own: saved with the session (saveExtra, text "gurdy2;"; "gurdy1;" still
//    loads), set by the factory presets (into the pattern on show), carried by user presets (GurdyProcessor).
//  - The message thread reads the patterns (saveExtra, user presets) through a sequence counter that the audio thread
//    bumps around every change, so a copy is never half old, half new, even when the kit's lock was not taken.

#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include "SkSpatial.h"
#include "GurdyEngine.h"
#include "GurdyParams.h"
#include "GurdyGen.h"

namespace gdy
{
    class Dsp
    {
    public:
        static constexpr int kScope = 512;

        // events from the window (SkProcessor::postEvent), applied on the audio thread
        enum Event
        {
            evNoteOn = 1,   // a = degree, b = id, c = velocity (0..1; 0 = the old fixed 0.85)
            evNoteOff,      // a = id
            evDrum,         // a = pad, b = velocity (0..1; 0 = the old fixed 0.9)
            evPunch,        // a = punch-in, b = on
            evDrumCell,     // a = pattern * 16 + row, b = step (0 to 63), c = 0 off, 1 on, 2 accented
            evMelCell,      // a = pattern * 64 + step, b = -1 hold, 0 rest, 1..10 degree, c = accent
            evClear,        // a = pattern (its length and step stay)
            evRecord,       // a = on
            evPanic,
            evSelect,       // a = pattern: now when stopped, at the next bar while playing
            evChain,        // a = on
            evChainSlot,    // a = slot, b = pattern or -1
            evCopy,         // a = from, b = to
            evStepX,        // 0.5.0: a = pattern * 64 + step, b = row (-1: the melody), c = the step's extras (sx)
            evPatShape      // 0.5.0: a = pattern, b = length (1 to 64), c = step rate (0 to 3)
        };

        struct View
        {
            int step = -1;               // the step playing, -1 when the pattern is stopped
            bool running = false, followHost = true, hostPlaying = false, rec = false, sustain = false;
            int inst = 2, root = 2, mode = 0, oct = 0, voices = 0;
            double bpm = 126.0, hostBpm = 120.0;
            Bank bank;                   // the four patterns, the chain, the pattern playing
            int queued = -1, chainPos = -1;
            std::uint8_t edited = 0;     // a bit per pattern: changed since a preset, a session or the window set it
            bool punch[kPunch] {};
            float scope[kScope] {};
        };

        Dsp() { loadPreset (0); editedMask = 0; }   // the factory pattern, once: a host's re-prepare keeps what you made
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine from the kit's clean copy with `dsp = pristine`: here that clears the
        // sound (voices, effects, tape) and takes the clean copy's random state, but keeps this engine's patterns and
        // settings, and allocates nothing.
        Dsp& operator= (const Dsp& o)
        {
            if (this != &o) { eng.reset(); eng.rng = o.eng.rng; restartState(); }
            return *this;
        }

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0;
            eng.prepare (rate);
            aMacro = 1.0 - std::exp (-(double) B / (0.015 * rate));
            reset();
        }
        void reset()
        {
            eng.reset(); restartState();
            std::fill (std::begin (ring), std::end (ring), 0.0f); ringW = 0;
        }
        void regenerate (unsigned int seed) { eng.rng.seed (seed); }
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return 0; }

        void setParams (const float* v)
        {
            // patterns staged by a preset, a session restore or the window (message thread) come in here
            const int pi = pendingPreset.exchange (-1);
            const bool ex = extraReady.load (std::memory_order_acquire), st = bankReady.load (std::memory_order_acquire);
            if (pi >= 0 || ex || st)
            {
                beginWrite();
                if (pi >= 0) { const int was = eng.bk.cur; loadPreset (pi); editedMask &= (std::uint8_t) ~(1u << was); }
                if (ex) { eng.bk = stagedExtra; eng.queued = -1; editedMask = 0; extraReady.store (false, std::memory_order_release); }
                if (st)
                {
                    const int keep = eng.bk.cur;
                    eng.bk = stagedBank;
                    eng.bk.cur = std::clamp (stagedKeepCur ? keep : eng.bk.cur, 0, kPats - 1);
                    editedMask = stagedEdited;
                    bankReady.store (false, std::memory_order_release);
                }
                endWrite();
            }

            eng.inst = std::clamp ((int) v[pInst], 0, kInst - 1);
            // the shape controls glide (15 ms, once a block); the mod wheel pushes the chosen one towards 100 %
            wheelSel = std::clamp ((int) v[pWheel], 0, 4);
            for (int i = 0; i < 32; ++i) macTarget[i / 4][i % 4] = v[pMacro0 + i] / 100.0;
            if (! macInit) { applyMacros (true); macInit = true; }
            const int root = std::clamp ((int) v[pKey], 0, 11), mode = std::clamp ((int) v[pMode], 0, kModes - 1), oct = std::clamp ((int) v[pOctave], 0, 2) - 1;
            if (root != eng.root || mode != eng.mode || oct != eng.oct) eng.setScale (root, mode, oct);
            auto& p = eng.p;
            p.drone = v[pDrone] > 0.5f ? 1 : 0; p.dlvl = v[pDroneLvl] / 100.0;
            tempo = v[pTempo]; p.swing = v[pSwing] / 100.0;
            p.rv = v[pReverb] / 100.0; p.size = v[pSize] / 100.0; p.ec = v[pEcho] / 100.0; p.fb = v[pRepeats] / 100.0;
            p.cons = v[pConsort] / 100.0; p.drive = v[pDrive] / 100.0; p.kpitch = v[pKitPitch] / 100.0; p.kdec = v[pKitDecay] / 100.0;
            p.klvl = v[pKitLevel] / 100.0; p.vol = v[pVolume] / 100.0;
            eng.bellDamp = std::clamp (v[pBellDamp] / 100.0, 0.0, 1.0);
            bendRange = std::clamp ((double) v[pBendRange], 0.0, 24.0);
            eng.bendTarget = std::pow (2.0, bendSemis * bendRange / 12.0);
            follow = v[pSync] < 0.5f; patternOn = v[pPlay] > 0.5f;
            p.bpm = std::clamp (follow ? hostBpm : tempo, 20.0, 400.0);
        }

        void setTransport (double bpm, double ppq, bool playing)
        {
            hostBpm = bpm > 0.0 && std::isfinite (bpm) ? bpm : 120.0; hostPpq = std::isfinite (ppq) ? ppq : 0.0; hostPlaying = playing; sinceHost = 0;
        }

        // GurdyProcessor says which of this block's "all off" messages (type 3) are All Sound Off (CC 120): the kit
        // sends All Notes Off (CC 123) and All Sound Off the same way. kinds[i] = 1 for sound off, 0 for notes off,
        // in the order they come. Messages past the list (or with none given) count as All Notes Off.
        void setAllOffKinds (const std::uint8_t* kinds, int n)
        {
            offN = std::clamp (n, 0, kOffMax); offIdx = 0;
            for (int i = 0; i < offN; ++i) offKinds[i] = kinds[i];
        }

        void midiEvent (int type, int channel, int d1, int d2)
        {
            if (type == 1)
            {
                if (channel == 10)
                {
                    if (d1 >= 24 && d1 <= 31) eng.punch (d1 - 24, true);
                    else if (d1 >= 12 && d1 <= 15) select (d1 - 12);
                    else
                    {
                        const int pad = padForNote (d1), vel = std::clamp (d2, 1, 127);
                        eng.drum (pad, vel / 127.0);
                        recordDrum (pad, vel >= 112);
                    }
                }
                else
                {
                    const int id = midiId (channel, d1);
                    if (sus[id - 1000]) { eng.noteOff (id); sus[id - 1000] = 0; }   // struck again under the pedal
                    eng.noteOn (id, d1, 0.3 + 0.7 * d2 / 127.0);
                    recordNote (d1, d2 >= 112);
                }
            }
            else if (type == 2)
            {
                if (channel == 10) { if (d1 >= 24 && d1 <= 31) eng.punch (d1 - 24, false); }
                else
                {
                    const int id = midiId (channel, d1);
                    if (sustain) sus[id - 1000] = 1; else eng.noteOff (id);
                }
            }
            else if (type == 3)
            {
                const bool soundOff = offIdx < offN && offKinds[offIdx] != 0;
                if (offIdx < offN) ++offIdx;
                clearSustain (false);
                if (soundOff)
                {
                    eng.soundOff();
                    for (int i = 0; i < kPunch; ++i) eng.punch (i, false);
                }
                else
                {
                    eng.releaseAll();
                    if (channel == 10) for (int i = 0; i < kPunch; ++i) eng.punch (i, false);
                }
            }
            else if (type == 4 && channel != 10)
            {
                if (d1 == 1) wheel = std::clamp (d2, 0, 127) / 127.0;
                else if (d1 == 64)
                {
                    const bool down = d2 >= 64;
                    if (sustain && ! down) { sustain = false; clearSustain (true); }
                    sustain = down;
                }
                else if (d1 == 121) { wheel = 0.0; bendSemis = 0.0; eng.bendTarget = 1.0; sustain = false; clearSustain (true); }   // Reset All Controllers
            }
            else if (type == 5 && channel != 10)
            {
                const int b = std::clamp (d1, 0, 16383) - 8192;
                bendSemis = b >= 0 ? b / 8191.0 : b / 8192.0;
                eng.bendTarget = std::pow (2.0, bendSemis * bendRange / 12.0);
            }
        }

        void event (int type, float a, float b, float c)
        {
            beginWrite();
            switch (type)
            {
                case evNoteOn:
                {
                    const int deg = std::clamp ((int) a, 1, 17);
                    const double vel = c > 0.0f ? std::clamp ((double) c, 0.05, 1.0) : 0.85;
                    eng.noteOn ((int) b, eng.deg2midi (deg), vel);
                    if (const int s = recStep(); s >= 0) { auto& pt = eng.pat(); pt.mel[s] = (std::int8_t) std::min (deg, 10); pt.macc[s] = vel >= 0.92 ? 1 : 0; markEdited (eng.bk.cur); }
                    break;
                }
                case evNoteOff: eng.noteOff ((int) a); break;
                case evDrum:
                {
                    const int pad = std::clamp ((int) a, 0, kKit - 1);
                    const double vel = b > 0.0f ? std::clamp ((double) b, 0.05, 1.0) : 0.9;
                    eng.drum (pad, vel);
                    recordDrum (pad, vel >= 0.92);
                    break;
                }
                case evPunch:    eng.punch ((int) a, b > 0.5f); break;
                case evDrumCell:
                {
                    const int pp = (int) a / 16, r = (int) a % 16, s = (int) b;
                    if (pp >= 0 && pp < kPats && r >= 0 && r < kKit && s >= 0 && s < kMaxSteps) { eng.bk.p[pp].drums[r][s] = (std::uint8_t) std::clamp ((int) c, 0, 2); markEdited (pp); }
                    break;
                }
                case evMelCell:
                {
                    const int pp = (int) a / kMaxSteps, s = (int) a % kMaxSteps;
                    if (pp >= 0 && pp < kPats && s >= 0 && s < kMaxSteps)
                    {
                        auto& pt = eng.bk.p[pp];
                        pt.mel[s] = (std::int8_t) std::clamp ((int) b, -1, 10);
                        pt.macc[s] = (c > 0.5f && pt.mel[s] > 0) ? 1 : 0;
                        markEdited (pp);
                    }
                    break;
                }
                case evClear:    { const int pp = (int) a; if (pp >= 0 && pp < kPats) { auto& pt = eng.bk.p[pp]; const auto l = pt.len, rt = pt.rate; pt = Pattern(); pt.len = l; pt.rate = rt; markEdited (pp); } break; }
                case evRecord:   rec = a > 0.5f; break;
                case evPanic:    eng.panic(); clearSustain (false); for (int i = 0; i < kPunch; ++i) eng.punch (i, false); break;
                case evSelect:   select ((int) a); break;
                case evChain:    eng.bk.chainOn = a > 0.5f; eng.chainPos = -1; break;
                case evChainSlot:{ const int k = (int) a; if (k >= 0 && k < kChain) eng.bk.chain[k] = (std::int8_t) std::clamp ((int) b, -1, kPats - 1); break; }
                case evCopy:
                {
                    const int f = (int) a, t = (int) b;
                    if (f >= 0 && f < kPats && t >= 0 && t < kPats && f != t) { eng.bk.p[t] = eng.bk.p[f]; markEdited (t); }
                    break;
                }
                case evStepX:
                {
                    const int pp = (int) a / kMaxSteps, s = (int) a % kMaxSteps, r = (int) b;
                    if (pp >= 0 && pp < kPats && s >= 0 && s < kMaxSteps && r >= -1 && r < kKit)
                    {
                        const auto x = (std::uint8_t) std::clamp ((int) c, 0, 63);
                        if (r < 0) eng.bk.p[pp].mx[s] = x; else eng.bk.p[pp].dx[r][s] = x;
                        markEdited (pp);
                    }
                    break;
                }
                case evPatShape:
                {
                    const int pp = (int) a;
                    if (pp >= 0 && pp < kPats)
                    {
                        auto& pt = eng.bk.p[pp];
                        pt.len = (std::uint8_t) std::clamp ((int) b, 1, kMaxSteps);
                        pt.rate = (std::uint8_t) std::clamp ((int) c, 0, kRates - 1);
                        markEdited (pp);
                    }
                    break;
                }
                default: break;
            }
            endWrite();
        }

        inline void process (double, double, double* out)
        {
            if (pos >= B) render();
            out[0] = bufL[pos]; out[1] = bufR[pos];
            ++pos; ++sinceHost; ++sampleClock;
        }

        void fillView (View& v) const
        {
            v.running = wasRunning; v.step = wasRunning ? eng.lastStep : -1;
            v.followHost = follow; v.hostPlaying = hostPlaying; v.rec = rec; v.sustain = sustain;
            v.inst = eng.inst; v.root = eng.root; v.mode = eng.mode; v.oct = eng.oct; v.voices = eng.voiceCount();
            v.bpm = eng.p.bpm; v.hostBpm = hostBpm; v.bank = eng.bk; v.queued = eng.queued; v.chainPos = eng.chainPos; v.edited = editedMask;
            for (int i = 0; i < kPunch; ++i) v.punch[i] = eng.punchOn (i);
            // the scope: from a rising zero crossing in the older half of the ring
            const int n = kRing, start = (ringW - n + n) % n;
            int z = 0;
            for (int i = 1; i < n - kScope; ++i)
            {
                const float a = ring[(start + i - 1) % n], b = ring[(start + i) % n];
                if (a < 0.0f && b >= 0.0f) { z = i; break; }
            }
            for (int i = 0; i < kScope; ++i) v.scope[i] = ring[(start + z + i) % n];
        }

        //======================================================================
        // message thread

        // Factory presets set the pattern on show (staged, taken in at the next block), unless the window said to keep it.
        void presetApplied (int index) { if (keepPatternOnce.exchange (false)) return; pendingPreset.store (index); }
        void keepPatternOnNextPreset (bool keep = true) { keepPatternOnce.store (keep); }

        // A whole set of patterns (undo, redo, a user preset): false while the last one still waits.
        bool stageBank (const Bank& b, bool keepCur, std::uint8_t edited)
        {
            if (bankReady.load (std::memory_order_acquire)) return false;
            stagedBank = b; stagedKeepCur = keepCur; stagedEdited = edited;
            bankReady.store (true, std::memory_order_release);
            return true;
        }

        // A consistent copy of the patterns (any thread but the audio thread).
        Bank readBank() const
        {
            for (int tries = 0; tries < 20000; ++tries)
            {
                const unsigned s1 = seq.load (std::memory_order_acquire);
                if ((s1 & 1u) == 0u)
                {
                    Bank b = eng.bk;
                    std::atomic_thread_fence (std::memory_order_acquire);
                    if (seq.load (std::memory_order_relaxed) == s1) return b;
                }
                std::this_thread::yield();
            }
            return eng.bk;
        }

        // The patterns, as text (saved with the session and in user presets).
        // (a restore that the audio thread has not taken in yet is written back as it came, so a save in between keeps it)
        std::string saveExtra() const { return bankToText (extraReady.load (std::memory_order_acquire) ? stagedExtra : readBank()); }
        bool loadExtra (const std::string& s)
        {
            if (extraReady.load (std::memory_order_acquire)) return false;   // the last one is still waiting
            Bank b = readBank();
            if (! textToBank (s, b)) return true;                           // nothing of ours: keep the patterns
            stagedExtra = b;
            extraReady.store (true, std::memory_order_release);
            return true;
        }

        // "gurdy3;cur=0;chain=1;order=01-3;A=<12 drum rows of 0/1/2, joined by '/'>|<melody steps>|<length>,<rate>|<extras>;B=...;"
        // A melody step is -1 (hold), 0 (rest) or a degree 1 to 10; "!" after a degree is an accent; a drum cell 2 is
        // an accented hit. The rows hold every step up to the pattern's length or its last used step, whichever is
        // later (steps past the length are kept, so making a pattern longer again brings them back). The extras, only
        // when a step has any: thirteen rows (the twelve drums, then the melody) of two hex digits a step, joined by
        // '/'. (gurdy2, before 0.5.0, had sixteen steps and no length, rate or extras: 0.4.0 reads a gurdy3 pattern's
        // first sixteen steps.)
        static std::string bankToText (const Bank& b)
        {
            std::string s = "gurdy3;cur=" + std::to_string (std::clamp (b.cur, 0, kPats - 1)) + ";chain=" + (b.chainOn ? "1" : "0") + ";order=";
            {
                std::string o; for (auto c : b.chain) o += c >= 0 ? (char) ('0' + c) : '-';
                while (! o.empty() && o.back() == '-') o.pop_back();   // the slots as they are, '-' for an empty one
                s += o + ';';
            }
            static const char* hex = "0123456789abcdef";
            for (int p = 0; p < kPats; ++p)
            {
                const Pattern& pt = b.p[p];
                int w = pt.length(); bool anyX = false;
                for (int i = 0; i < kMaxSteps; ++i)
                {
                    bool used = pt.mel[i] != 0 || pt.mx[i] != 0;
                    for (int r = 0; r < kKit; ++r) used = used || pt.drums[r][i] != 0 || pt.dx[r][i] != 0;
                    if (used) w = std::max (w, i + 1);
                    anyX = anyX || pt.mx[i] != 0;
                    for (int r = 0; r < kKit; ++r) anyX = anyX || pt.dx[r][i] != 0;
                }
                s += (char) ('A' + p); s += '=';
                for (int r = 0; r < kKit; ++r) { for (int i = 0; i < w; ++i) s += (char) ('0' + std::min<int> (2, pt.drums[r][i])); if (r < kKit - 1) s += '/'; }
                s += '|';
                for (int i = 0; i < w; ++i) { s += std::to_string ((int) pt.mel[i]); if (pt.macc[i] && pt.mel[i] > 0) s += '!'; if (i < w - 1) s += ','; }
                s += '|' + std::to_string (pt.length()) + ',' + std::to_string (pt.stepRate());
                if (anyX)
                {
                    s += '|';
                    for (int r = 0; r <= kKit; ++r)
                    {
                        for (int i = 0; i < w; ++i) { const int x = r < kKit ? pt.dx[r][i] : pt.mx[i]; s += hex[(x >> 4) & 15]; s += hex[x & 15]; }
                        if (r < kKit) s += '/';
                    }
                }
                s += ';';
            }
            return s;
        }

        // Reads "gurdy1;" (one pattern: it goes into A, the rest is cleared) and "gurdy2;", "gurdy3;" or later (what it knows of
        // it; a newer version's extra fields are skipped). False: nothing of ours, so `b` stays as it is. Never reads
        // past the text; a number is read to four digits at most.
        static bool textToBank (const std::string& s, Bank& b)
        {
            if (s.rfind ("gurdy", 0) != 0) return false;
            size_t at = 5; int ver = 0;
            if (! readInt (s, at, ver) || at >= s.size() || s[at] != ';' || ver < 1) return false;
            ++at;
            if (ver == 1)
            {
                Pattern p;
                for (int r = 0; r < kKit; ++r)
                {
                    for (int i = 0; i < kSteps; ++i, ++at) if (at < s.size()) p.drums[r][i] = s[at] == '1' ? 1 : 0;
                    ++at;   // ';'
                }
                for (int i = 0; i < kSteps && at < s.size(); ++i)
                {
                    int v = 0; size_t q = at;
                    if (readInt (s, q, v)) p.mel[i] = (std::int8_t) std::clamp (v, -1, 10);
                    const size_t e = s.find (',', at);
                    if (e == std::string::npos) break;
                    at = e + 1;
                }
                Bank nb; nb.p[0] = p; nb.cur = 0;
                b = nb;
                return true;
            }
            // version 2 and later: key=value fields; what is not known is skipped
            Bank nb = b; bool any = false;
            while (at < s.size())
            {
                const size_t e = std::min (s.find (';', at), s.size());
                const std::string f = s.substr (at, e - at);
                at = e + 1;
                const size_t eq = f.find ('=');
                if (eq == std::string::npos) continue;
                const std::string k = f.substr (0, eq), v = f.substr (eq + 1);
                if (k == "cur") { size_t q = 0; int c = 0; if (readInt (v, q, c)) nb.cur = std::clamp (c, 0, kPats - 1); }
                else if (k == "chain") nb.chainOn = ! v.empty() && v[0] == '1';
                else if (k == "order")
                {
                    for (auto& c : nb.chain) c = -1;
                    int n = 0;
                    for (char ch : v)
                    {
                        if (n >= kChain) break;
                        if (ch >= '0' && ch < '0' + kPats) nb.chain[n++] = (std::int8_t) (ch - '0');
                        else if (ch == '-') nb.chain[n++] = -1;
                    }
                }
                else if (k.size() == 1 && k[0] >= 'A' && k[0] < 'A' + kPats)
                {
                    // the fields, split at '|': drums, melody, then (gurdy3) shape and extras
                    std::string part[4]; { size_t q0 = 0; for (int i = 0; i < 4; ++i) { const size_t e2 = v.find ('|', q0); part[i] = v.substr (q0, e2 == std::string::npos ? std::string::npos : e2 - q0); if (e2 == std::string::npos) break; q0 = e2 + 1; } }
                    Pattern p; size_t q = 0;
                    const std::string& dr = part[0];
                    for (int r = 0; r < kKit && q < dr.size(); ++r)
                    {
                        for (int i = 0; i < kMaxSteps && q < dr.size() && dr[q] != '/'; ++i, ++q)
                            p.drums[r][i] = (std::uint8_t) (dr[q] == '2' ? 2 : dr[q] == '1' ? 1 : 0);
                        while (q < dr.size() && dr[q] != '/') ++q;
                        if (q < dr.size()) ++q;
                    }
                    const std::string& ml = part[1];
                    q = 0;
                    for (int i = 0; i < kMaxSteps && q < ml.size(); ++i)
                    {
                        int x = 0;
                        if (readInt (ml, q, x)) p.mel[i] = (std::int8_t) std::clamp (x, -1, 10);
                        if (q < ml.size() && ml[q] == '!') { p.macc[i] = p.mel[i] > 0 ? 1 : 0; ++q; }
                        while (q < ml.size() && ml[q] != ',') ++q;
                        if (q < ml.size()) ++q;
                    }
                    if (! part[2].empty())
                    {
                        q = 0; int l = kSteps, rt = 1;
                        if (readInt (part[2], q, l)) p.len = (std::uint8_t) std::clamp (l, 1, kMaxSteps);
                        if (q < part[2].size() && part[2][q] == ',') { ++q; if (readInt (part[2], q, rt)) p.rate = (std::uint8_t) std::clamp (rt, 0, kRates - 1); }
                    }
                    if (! part[3].empty())
                    {
                        const std::string& xs = part[3]; q = 0;
                        auto hv = [] (char ch) { return ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1; };
                        for (int r = 0; r <= kKit && q < xs.size(); ++r)
                        {
                            for (int i = 0; i < kMaxSteps && q + 1 < xs.size() && xs[q] != '/' && xs[q + 1] != '/'; ++i, q += 2)
                            {
                                const int h = hv (xs[q]), l2 = hv (xs[q + 1]);
                                const auto x = (std::uint8_t) (h < 0 || l2 < 0 ? 0 : ((h << 4) | l2) & 63);
                                if (r < kKit) p.dx[r][i] = x; else p.mx[i] = x;
                            }
                            while (q < xs.size() && xs[q] != '/') ++q;
                            if (q < xs.size()) ++q;
                        }
                    }
                    nb.p[k[0] - 'A'] = p; any = true;
                }
            }
            if (! any) return false;
            b = nb;
            return true;
        }

        const Engine& engine() const { return eng; }   // for tests and the stem render
        Engine& engine() { return eng; }

        // Offline stems (GurdyExport.h): after enableStems(), each process() also leaves that sample's five stems
        // (Engine's Stem order: mix, drums, melody, drone, effect returns) for stemSample(). Never in the plugin's own
        // engine: only a private copy rendered on a background thread.
        void enableStems()
        {
            for (int c = 0; c < kStems; ++c) { stemOut.L[c] = stemL[c]; stemOut.R[c] = stemR[c]; }
            eng.stems = &stemOut;
        }
        void stemSample (double* l, double* r) const
        {
            const int i = std::clamp (pos - 1, 0, B - 1);
            for (int c = 0; c < kStems; ++c) { l[c] = stemL[c][i]; r[c] = stemR[c][i]; }
        }

    private:
        static constexpr long long kNoStep = -(1LL << 60);
        static constexpr int kRing = 1024, kOffMax = 64;

        Engine eng;
        double rate = 48000.0, tempo = 126.0;
        double bufL[B] {}, bufR[B] {}; int pos = B;
        // the host's clock: its values at the start of the host's block, and the samples played out since then
        double hostBpm = 120.0, hostPpq = 0.0; bool hostPlaying = false; long long sinceHost = 0;
        long long hostStep = kNoStep;
        bool follow = true, patternOn = true, wasRunning = false, rec = false;
        // where the steps fell (in samples played out), for Record
        long long sampleClock = 0, stepClock = 0, prevStepClock = 0; int prevStep = -1;
        std::atomic<int> pendingPreset { -1 };
        std::atomic<bool> keepPatternOnce { false };
        std::atomic<bool> extraReady { false }, bankReady { false };
        Bank stagedExtra, stagedBank; bool stagedKeepCur = true; std::uint8_t stagedEdited = 0;
        std::atomic<unsigned> seq { 0 }; int writeDepth = 0;
        std::uint8_t editedMask = 0;
        float ring[kRing] {}; int ringW = 0;
        StemOut stemOut; double stemL[kStems][B] {}, stemR[kStems][B] {};
        // MIDI controllers and the shape controls
        double macTarget[kInst][4] {}, aMacro = 0.1, wheel = 0.0, wheelNow = 0.0, bendSemis = 0.0, bendRange = 2.0;
        int wheelSel = 1; bool macInit = false, sustain = false;
        std::uint8_t sus[17 * 128] {};
        std::uint8_t offKinds[kOffMax] {}; int offN = 0, offIdx = 0;

        static int midiId (int channel, int note) { return 1000 + std::clamp (channel, 0, 16) * 128 + std::clamp (note, 0, 127); }

        void restartState()
        {
            pos = B; hostStep = kNoStep; wasRunning = false; sampleClock = stepClock = prevStepClock = 0; prevStep = -1;
            std::fill (std::begin (sus), std::end (sus), (std::uint8_t) 0); sustain = false; macInit = false;
            wheelNow = wheel; offN = offIdx = 0;
        }

        void beginWrite() { if (writeDepth++ == 0) seq.fetch_add (1u, std::memory_order_acq_rel); }
        void endWrite()   { if (--writeDepth == 0) seq.fetch_add (1u, std::memory_order_release); }
        void markEdited (int p) { editedMask |= (std::uint8_t) (1u << p); }

        // a whole number with an optional sign, at most four digits kept (more are read past); false if there is none
        static bool readInt (const std::string& s, size_t& at, int& out)
        {
            size_t q = at; bool neg = false;
            if (q < s.size() && (s[q] == '-' || s[q] == '+')) { neg = s[q] == '-'; ++q; }
            int v = 0, n = 0;
            while (q < s.size() && s[q] >= '0' && s[q] <= '9') { if (n < 4) v = v * 10 + (s[q] - '0'); ++n; ++q; }
            if (n == 0) return false;
            if (n > 4) v = 9999;
            out = neg ? -v : v; at = q;
            return true;
        }

        // channel 10: the twelve pads from 36 up (every octave); General MIDI's notes below them
        static int padForNote (int note)
        {
            switch (note)
            {
                case 35: return 0;            // Acoustic Bass Drum: the frame drum
                case 34: return 7;            // Metronome Bell: the handbell
                case 33: case 32: return 5;   // Metronome Click, Square Click: the clapper
                default: return ((note - 36) % 12 + 12) % 12;
            }
        }

        void select (int p)
        {
            if (p < 0 || p >= kPats) return;
            beginWrite();
            if (wasRunning) eng.queued = p;
            else { eng.bk.cur = p; eng.queued = -1; }
            endWrite();
        }

        void clearSustain (bool release)
        {
            for (int i = 0; i < (int) sizeof (sus); ++i) if (sus[i]) { if (release) eng.noteOff (1000 + i); sus[i] = 0; }
            if (! release) sustain = false;
        }

        // the shape controls, once a block: a 15 ms glide to the parameters, the mod wheel on the chosen control
        void applyMacros (bool snap)
        {
            wheelNow = snap ? wheel : wheelNow + (wheel - wheelNow) * aMacro;
            if (std::abs (wheel - wheelNow) < 1.0e-6) wheelNow = wheel;
            for (int i = 0; i < kInst; ++i)
                for (int k = 0; k < 4; ++k)
                {
                    double t = macTarget[i][k];
                    if (i == eng.inst && wheelSel == k + 1) t += wheelNow * (1.0 - t);
                    double& m = eng.macros[i][k];
                    m = snap ? t : m + (t - m) * aMacro;
                    if (std::abs (t - m) < 1.0e-7) m = t;
                }
        }

        void loadPreset (int index)
        {
            constexpr int nOld = (int) (sizeof (kPatterns) / sizeof (kPatterns[0]));
            if (index >= nOld && index < nOld + gen::kNumSongs)
            {
                // 0.5.0's presets: a whole song, four patterns and a chain, built from its recipe
                gen::makeSong (gen::kSongs[index - nOld], eng.bk);
                eng.queued = -1; eng.chainPos = -1; eng.forgetHost(); editedMask = 0;
                return;
            }
            if (index < 0 || index >= nOld) return;
            const auto& src = kPatterns[index]; Pattern p;
            for (int r = 0; r < kKit; ++r) if (src.drums[r] != nullptr) for (int i = 0; i < kSteps; ++i) p.drums[r][i] = src.drums[r][i] == 'x' ? 1 : 0;
            for (int i = 0; i < kSteps; ++i) p.mel[i] = src.mel[i];
            eng.pat() = p;
        }

        // Record: a hit lands on the step playing, or on the next one past its half (the prototype's rule). The engine
        // renders ahead of what is heard, so the newest step may not have begun yet: then the one before it is playing.
        int recStep() const
        {
            if (! rec || ! wasRunning || eng.lastStep < 0) return -1;
            int s = eng.lastStep; long long since = sampleClock - stepClock;
            if (since < 0) { if (prevStep < 0) return eng.lastStep; s = prevStep; since = sampleClock - prevStepClock; }
            const double len = eng.patStepLen();
            return (double) since > len / 2 ? (s + 1) % eng.patLen() : s;
        }
        void recordDrum (int pad, bool accent)
        {
            const int s = recStep(); if (s < 0) return;
            beginWrite(); auto& c = eng.pat().drums[pad][s]; c = (std::uint8_t) std::max<int> (c, accent ? 2 : 1); markEdited (eng.bk.cur); endWrite();
        }
        // a MIDI note: the nearest degree of the mode, folded by octaves into the melody row's ten degrees
        void recordNote (int note, bool accent)
        {
            const int s = recStep(); if (s < 0) return;
            int best = 1, bestD = 1 << 30;
            for (int d = 1; d <= 10; ++d)
            {
                const int m = eng.deg2midi (d);
                for (int o = -10; o <= 10; ++o)
                {
                    const int dist = std::abs (note - (m + 12 * o)) * 64 + std::abs (o) * 2 + (d > 7 ? 1 : 0);
                    if (dist < bestD) { bestD = dist; best = d; }
                }
            }
            beginWrite(); auto& pt = eng.pat(); pt.mel[s] = (std::int8_t) best; pt.macc[s] = accent ? 1 : 0; markEdited (eng.bk.cur); endWrite();
        }

        // the host's step at a bar position (the playing pattern's steps, swung in pairs) and where the next step starts
        double pairLen() const { return 2.0 / stepsPerBeat (eng.pat().stepRate()); }
        long long stepAt (double ppq) const
        {
            const double pl = pairLen(), pairs = ppq / pl, pair = std::floor (pairs), sw = eng.p.swing * 0.6;
            return (long long) pair * 2 + ((pairs - pair) >= 0.5 * (1.0 + sw) ? 1 : 0);
        }
        double nextBoundary (double ppq) const
        {
            const double pl = pairLen(), pairs = ppq / pl, pair = std::floor (pairs), sw = eng.p.swing * 0.6, mid = 0.5 * (1.0 + sw);
            return ((pairs - pair) < mid ? pair + mid : pair + 1.0) * pl;
        }
        static long long floorDiv (long long a, long long b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
        void noteStep (int off) { prevStep = stepNow; prevStepClock = stepClock; stepNow = eng.lastStep; stepClock = sampleClock + off; }
        int stepNow = -1;

        void render()
        {
            beginWrite();
            const bool running = patternOn && (follow ? hostPlaying : true);
            if (follow)
            {
                if (eng.playing) eng.setPlaying (false);
                if (! running && wasRunning) { eng.noteOff (Engine::kSeqId); hostStep = kNoStep; eng.lastStep = -1; eng.forgetHost(); }
            }
            else
            {
                hostStep = kNoStep;
                eng.setPlaying (running);
            }
            if (running != wasRunning) { stepNow = prevStep = -1; }
            wasRunning = running;
            applyMacros (false);
            // the block is cut where a step falls, so the step starts within a sample of its time
            int off = 0;
            while (off < B)
            {
                int n = B - off;
                if (follow && running)
                {
                    // (a thousandth of a sample ahead, so a step that falls on a whole sample is not put one sample
                    // late by the rounding of the host's bar position: the same sample at every host block size)
                    const double pps = hostBpm / (60.0 * rate);
                    const double ppq = hostPpq + ((double) (sinceHost + off) + 1.0e-3) * pps;
                    const long long s = stepAt (ppq);
                    if (s != hostStep)
                    {
                        const int rateWas = eng.pat().stepRate();
                        hostStep = s; eng.hostStep (s); noteStep (off);
                        // a pattern with another step began: count the host's steps in its step from here
                        if (eng.pat().stepRate() != rateWas) { hostStep = stepAt (ppq); eng.rebaseHost (hostStep); }
                    }
                    const double k = (nextBoundary (ppq) - ppq) / pps;
                    if (k < (double) n) n = std::clamp ((int) std::ceil (k - 1.0e-9), 1, n);
                    const double rr = eng.nextRepIn();
                    if (rr < (double) n) n = std::clamp ((int) std::ceil (rr - 1.0e-9), 1, n);
                    eng.block (bufL, bufR, off, n);
                }
                else if (! follow && running)
                {
                    // the engine fires a step at the start of the piece in which its counter runs out
                    const double c = eng.ctr;
                    if (c > 1.0 && c < (double) n) n = std::max (1, (int) std::ceil (c) - 1);
                    const double rr = eng.nextRepIn();
                    if (rr < (double) n) n = std::clamp ((int) std::ceil (rr - 1.0e-9), 1, n);
                    const int before = eng.lastStep;
                    eng.block (bufL, bufR, off, n);
                    if (eng.lastStep != before) noteStep (off);
                }
                else eng.block (bufL, bufR, off, n);
                off += n;
            }
            endWrite();
            for (int i = 0; i < B; ++i) { ring[ringW] = (float) (0.5 * (bufL[i] + bufR[i])); ringW = (ringW + 1) % kRing; }
            pos = 0;
        }
    };
}
