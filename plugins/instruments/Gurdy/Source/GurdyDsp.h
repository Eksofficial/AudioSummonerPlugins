#pragma once

// Gurdy's kit engine: GurdyEngine.h (the prototype's engine, ported) behind the Summoner Kit's Dsp contract.
//  - The engine renders 32 samples at a time, like the prototype; process() hands them out one by one. Notes,
//    pads and punch-ins start at the next 32-sample block (under 1 ms at 44.1 kHz and up), as in the prototype.
//  - The 16-step pattern follows the host (its tempo, and steps locked to its bar position, swing included) or
//    runs free at the Tempo control.
//  - MIDI: channel 10 plays the kit (note 36 up: the twelve pads, repeating every octave) and notes 24 to 31 hold
//    the eight punch-ins; every other channel plays the chosen instrument chromatically.
//  - The pattern is engine state of its own: saved with the session (saveExtra), set by the factory presets.

#include <atomic>
#include <cstdio>
#include <string>
#include "SkSpatial.h"
#include "GurdyEngine.h"
#include "GurdyParams.h"

namespace gdy
{
    class Dsp
    {
    public:
        static constexpr int kScope = 512;

        // events from the window (SkProcessor::postEvent), applied on the audio thread
        enum Event { evNoteOn = 1, evNoteOff, evDrum, evPunch, evDrumCell, evMelCell, evClear, evRecord, evPanic };

        struct View
        {
            int step = -1;               // the step playing, -1 when the pattern is stopped
            bool running = false, followHost = true, hostPlaying = false, rec = false;
            int inst = 2, root = 2, mode = 0, oct = 0, voices = 0;
            double bpm = 126.0;
            Pattern pat;
            bool punch[kPunch] {};
            float scope[kScope] {};
        };

        Dsp() = default;
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine from the kit's clean copy with `dsp = pristine`: here that clears the
        // sound (voices, effects, tape) and takes the clean copy's random state, but keeps this engine's pattern and
        // settings, and allocates nothing.
        Dsp& operator= (const Dsp& o)
        {
            if (this != &o) { eng.reset(); eng.rng = o.eng.rng; pos = B; hostStep = kNoStep; wasRunning = false; }
            return *this;
        }

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0;
            eng.prepare (rate);
            loadPreset (0);
            reset();
        }
        void reset()
        {
            eng.reset(); pos = B; hostStep = kNoStep; wasRunning = false; sinceStep = 0;
            std::fill (std::begin (ring), std::end (ring), 0.0f); ringW = 0;
        }
        void regenerate (unsigned int seed) { eng.rng.seed (seed); }
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return 0; }

        void setParams (const float* v)
        {
            // a pattern staged by a preset or a session restore (message thread) comes in here
            if (const int pi = pendingPreset.exchange (-1); pi >= 0) loadPreset (pi);
            if (extraReady.load (std::memory_order_acquire)) { eng.pat = staged; extraReady.store (false, std::memory_order_release); }

            eng.inst = std::clamp ((int) v[pInst], 0, kInst - 1);
            for (int i = 0; i < 32; ++i) eng.macros[i / 4][i % 4] = v[pMacro0 + i] / 100.0;
            const int root = std::clamp ((int) v[pKey], 0, 11), mode = std::clamp ((int) v[pMode], 0, kModes - 1), oct = std::clamp ((int) v[pOctave], 0, 2) - 1;
            if (root != eng.root || mode != eng.mode || oct != eng.oct) eng.setScale (root, mode, oct);
            auto& p = eng.p;
            p.drone = v[pDrone] > 0.5f ? 1 : 0; p.dlvl = v[pDroneLvl] / 100.0;
            tempo = v[pTempo]; p.swing = v[pSwing] / 100.0;
            p.rv = v[pReverb] / 100.0; p.size = v[pSize] / 100.0; p.ec = v[pEcho] / 100.0; p.fb = v[pRepeats] / 100.0;
            p.cons = v[pConsort] / 100.0; p.drive = v[pDrive] / 100.0; p.kpitch = v[pKitPitch] / 100.0; p.kdec = v[pKitDecay] / 100.0;
            p.klvl = v[pKitLevel] / 100.0; p.vol = v[pVolume] / 100.0;
            follow = v[pSync] < 0.5f; patternOn = v[pPlay] > 0.5f;
            p.bpm = std::clamp (follow ? hostBpm : tempo, 20.0, 400.0);
        }

        void setTransport (double bpm, double ppq, bool playing)
        {
            hostBpm = bpm > 0.0 ? bpm : 120.0; hostPpq = ppq; hostPlaying = playing; sinceHost = 0;
        }

        void midiEvent (int type, int channel, int d1, int d2)
        {
            if (type == 1)
            {
                if (channel == 10)
                {
                    if (d1 >= 24 && d1 <= 31) eng.punch (d1 - 24, true);
                    else eng.drum (((d1 - 36) % 12 + 12) % 12, d2 / 127.0);
                }
                else eng.noteOn (midiId (channel, d1), d1, 0.3 + 0.7 * d2 / 127.0);
            }
            else if (type == 2)
            {
                if (channel == 10) { if (d1 >= 24 && d1 <= 31) eng.punch (d1 - 24, false); }
                else eng.noteOff (midiId (channel, d1));
            }
            else if (type == 3)
            {
                eng.releaseAll();
                if (channel == 10) for (int i = 0; i < kPunch; ++i) eng.punch (i, false);
            }
        }

        void event (int type, float a, float b, float c)
        {
            switch (type)
            {
                case evNoteOn:
                {
                    const int deg = std::clamp ((int) a, 1, 17);
                    eng.noteOn ((int) b, eng.deg2midi (deg), 0.85);
                    if (const int s = recStep(); s >= 0) eng.pat.mel[s] = (std::int8_t) std::min (deg, 10);
                    break;
                }
                case evNoteOff: eng.noteOff ((int) a); break;
                case evDrum:
                {
                    const int pad = std::clamp ((int) a, 0, kKit - 1);
                    eng.drum (pad, 0.9);
                    if (const int s = recStep(); s >= 0) eng.pat.drums[pad][s] = 1;
                    break;
                }
                case evPunch:    eng.punch ((int) a, b > 0.5f); break;
                case evDrumCell: { const int r = (int) a, s = (int) b; if (r >= 0 && r < kKit && s >= 0 && s < kSteps) eng.pat.drums[r][s] = c > 0.5f ? 1 : 0; break; }
                case evMelCell:  { const int s = (int) a; if (s >= 0 && s < kSteps) eng.pat.mel[s] = (std::int8_t) std::clamp ((int) b, -1, 10); break; }
                case evClear:    eng.pat = Pattern(); break;
                case evRecord:   rec = a > 0.5f; break;
                case evPanic:    eng.panic(); for (int i = 0; i < kPunch; ++i) eng.punch (i, false); break;
                default: break;
            }
        }

        inline void process (double, double, double* out)
        {
            if (pos >= B) render();
            out[0] = bufL[pos]; out[1] = bufR[pos];
            ++pos;
        }

        void fillView (View& v) const
        {
            v.running = wasRunning; v.step = wasRunning ? eng.lastStep : -1;
            v.followHost = follow; v.hostPlaying = hostPlaying; v.rec = rec;
            v.inst = eng.inst; v.root = eng.root; v.mode = eng.mode; v.oct = eng.oct; v.voices = eng.voiceCount();
            v.bpm = eng.p.bpm; v.pat = eng.pat;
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

        // Factory presets set the pattern too (message thread: staged, taken in at the next block).
        void presetApplied (int index) { pendingPreset.store (index); }

        // The pattern, as text: "gurdy1;" then twelve rows of sixteen 0/1, then the sixteen melody steps.
        std::string saveExtra() const
        {
            std::string s = "gurdy1;";
            for (int r = 0; r < kKit; ++r) { for (int i = 0; i < kSteps; ++i) s += eng.pat.drums[r][i] ? '1' : '0'; s += ';'; }
            for (int i = 0; i < kSteps; ++i) { s += std::to_string ((int) eng.pat.mel[i]); if (i < kSteps - 1) s += ','; }
            return s;
        }
        bool loadExtra (const std::string& s)
        {
            if (extraReady.load (std::memory_order_acquire)) return false;   // the last one is still waiting
            if (s.rfind ("gurdy1;", 0) != 0) return true;                  // nothing of ours (an older session): keep the pattern
            Pattern p; size_t at = 7;   // after "gurdy1;"
            for (int r = 0; r < kKit; ++r)
            {
                for (int i = 0; i < kSteps; ++i, ++at) if (at < s.size()) p.drums[r][i] = s[at] == '1' ? 1 : 0;
                ++at;   // ';'
            }
            for (int i = 0; i < kSteps && at < s.size(); ++i)
            {
                const size_t e = s.find (',', at);
                p.mel[i] = (std::int8_t) std::clamp (std::atoi (s.substr (at, e == std::string::npos ? std::string::npos : e - at).c_str()), -1, 10);
                if (e == std::string::npos) break;
                at = e + 1;
            }
            staged = p;
            extraReady.store (true, std::memory_order_release);
            return true;
        }

        const Engine& engine() const { return eng; }   // for tests
        Engine& engine() { return eng; }

    private:
        static constexpr long long kNoStep = -(1LL << 60);
        static constexpr int kRing = 1024;

        Engine eng;
        double rate = 48000.0, tempo = 126.0;
        double bufL[B] {}, bufR[B] {}; int pos = B;
        // the host's clock
        double hostBpm = 120.0, hostPpq = 0.0; bool hostPlaying = false; long long sinceHost = 0;
        long long hostStep = kNoStep;
        bool follow = true, patternOn = true, wasRunning = false, rec = false;
        long long sinceStep = 0; int seenStep = -1;
        std::atomic<int> pendingPreset { -1 };
        std::atomic<bool> extraReady { false };
        Pattern staged;
        float ring[kRing] {}; int ringW = 0;

        static int midiId (int channel, int note) { return 1000 + channel * 128 + note; }

        void loadPreset (int index)
        {
            if (index < 0 || index >= (int) (sizeof (kPatterns) / sizeof (kPatterns[0]))) return;
            const auto& src = kPatterns[index]; Pattern p;
            for (int r = 0; r < kKit; ++r) if (src.drums[r] != nullptr) for (int i = 0; i < kSteps; ++i) p.drums[r][i] = src.drums[r][i] == 'x' ? 1 : 0;
            for (int i = 0; i < kSteps; ++i) p.mel[i] = src.mel[i];
            eng.pat = p;
        }

        // Record: a pad hit lands on the step playing, or on the next one past its half (the prototype's rule).
        int recStep() const
        {
            if (! rec || ! wasRunning || eng.lastStep < 0) return -1;
            const double len = eng.stepLen();
            return (double) sinceStep > len / 2 ? (eng.lastStep + 1) % kSteps : eng.lastStep;
        }

        void render()
        {
            const bool running = patternOn && (follow ? hostPlaying : true);
            if (follow)
            {
                if (eng.playing) eng.setPlaying (false);
                if (running)
                {
                    // the step at this block's first sample, from the host's bar position (sixteenths, swung in pairs)
                    const double ppq = hostPpq + (double) sinceHost * hostBpm / (60.0 * rate);
                    const double pairs = ppq / 0.5, pair = std::floor (pairs), sw = eng.p.swing * 0.6;
                    const long long s = (long long) pair * 2 + ((pairs - pair) >= 0.5 * (1.0 + sw) ? 1 : 0);
                    if (s != hostStep) { hostStep = s; eng.externalStep ((int) (((s % kSteps) + kSteps) % kSteps)); }
                }
                else if (wasRunning) { eng.noteOff (Engine::kSeqId); hostStep = kNoStep; eng.lastStep = -1; }
            }
            else
            {
                hostStep = kNoStep;
                eng.setPlaying (running);
            }
            wasRunning = running;
            eng.block (bufL, bufR, 0, B);
            if (eng.lastStep != seenStep) { seenStep = eng.lastStep; sinceStep = B; } else sinceStep += B;
            sinceHost += B;
            for (int i = 0; i < B; ++i) { ring[ringW] = (float) (0.5 * (bufL[i] + bufR[i])); ringW = (ringW + 1) % kRing; }
            pos = 0;
        }
    };
}
