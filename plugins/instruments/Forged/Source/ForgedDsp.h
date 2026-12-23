#pragma once

// Forged's kit engine: ForgedEngine.h behind the Summoner Kit's Dsp contract.
//  - The engine renders 32 samples at a time, at the end of each 32 output samples. A note or a click starts at the
//    sample it falls on: the hit waits inside its first block for as many samples as the note came after that block
//    began, so every hit lands exactly 32 + the limiter's look-ahead after it was played (the latency the host is told).
//  - MIDI: notes 36 to 51 play the sixteen pads, any channel, with velocity scaled by the Velocity control. Other notes
//    play the same sixteen again (every 16 notes above and below) unless "Notes 36 to 51 only" is on.
//  - The output follows the track: stereo (binaural is taken as stereo), 5.1 or 7.1. The kit's LFE Send feeds the sub.
//  - The sixteen pads are the window's: it owns the bank (with undo and redo), saves it with the session (saveExtra)
//    and hands each change to the audio thread whole (a triple buffer, no lock and no queue on the audio side). A
//    restore (loadExtra) sets the window's bank the same way, so what is saved is always what the window shows.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>
#include "SkSpatial.h"
#include "ForgedEngine.h"
#include "ForgedKits.h"
#include "ForgedParams.h"

namespace fgd
{
    inline void masterFromParams (const float* v, Master& p)
    {
        p.rv = v[pReverb] / 100.0; p.size = v[pSize] / 100.0; p.pre = v[pPre] / 100.0;
        p.tmix = v[pTexMix] / 100.0; p.tdrive = v[pTexDrive] / 100.0; p.ttime = v[pTexTime] / 100.0;
        p.tfb = v[pTexFb] / 100.0; p.tmotion = v[pTexMotion] / 100.0; p.ttone = v[pTexTone] / 100.0;
        p.smash = v[pSmash] / 100.0; p.glue = v[pGlue] / 100.0; p.drive = v[pDrive] / 100.0; p.width = v[pWidth] / 100.0;
        p.cut = v[pCut] / 100.0; p.grit = v[pGrit] / 100.0; p.vol = v[pVolume] / 100.0;
    }

    class Dsp
    {
    public:
        // events from the window (SkProcessor::postEvent): evPlay (pad, velocity 0..1), evPanic
        enum Event { evPlay = 1, evPanic };
        static constexpr int kUndoSteps = 100;

        struct ForgedView
        {
            fgd::View v;            // meters, voices on the speaker ring
            int lastPad = -1; unsigned hits = 0;
            double bpm = 120.0;
        };
        using View = ForgedView;

        Dsp() { ui.pub.writeSlot() = ui.bank; ui.pub.publish(); }
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine from the kit's clean copy with `dsp = pristine`: clear the sound and take
        // the clean copy's random state, keep the pads and settings, allocate nothing.
        Dsp& operator= (const Dsp& o)
        {
            if (this != &o) { eng.reset(); seedRng = o.seedRng; pos = 0; for (auto& r : eng.outBlk) for (auto& x : r) x = 0.0; }   // (the last block was played again: a click)
            return *this;
        }

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0;
            eng.prepare (rate);
            reset();
        }
        void reset()
        {
            eng.reset(); pos = 0;
            for (auto& r : eng.outBlk) for (auto& x : r) x = 0.0;
            for (auto& pk : pkHold) pk = 0.0f;
            grHold = 1.0f;
        }
        void regenerate (unsigned int seed) { seedRng = Rng (seed ? seed : 0x9e3779b9u); }
        void setOutput (sk::OutMode m, double lfe)
        {
            eng.setFormat (m == sk::OutMode::surround71 ? 2 : m == sk::OutMode::surround51 ? 1 : 0);
            eng.p.lfe = std::clamp (lfe, 0.0, 1.0);
        }
        void setTransport (double bpm, double, bool) { if (bpm > 1.0 && std::isfinite (bpm)) eng.bpm = bpm; }
        void command (int) {}
        // the 32-sample block plus the limiter's look-ahead and its true-peak window
        int getLatencySamples() const { return kBlk + eng.latency(); }

        void setParams (const float* v)
        {
            if (ui.pub.take()) eng.bank = ui.pub.frontSlot();
            masterFromParams (v, eng.p);
            for (int k = 0; k < kPads; ++k) eng.setPadLevel (k, v[pPad1 + k] / 100.0);
            velSens = v[pVelocity] / 100.0;
            notesOnly = v[pNotesOnly] > 0.5f;
            eng.fold = v[pFold] > 0.5f;
            eng.update();
        }

        // note-ons play the pads at the sample they fall on (the kit calls this just before that sample's process())
        void midiEvent (int type, int, int d1, int d2)
        {
            if (type == 1 && d2 > 0)
            {
                if (notesOnly && (d1 < 36 || d1 > 51)) return;
                const double vel = 1.0 - velSens * (1.0 - d2 / 127.0);
                eng.trigger ((((d1 - 36) % kPads) + kPads) % kPads, vel, seedRng.u32() | 1u, pos);
            }
            // one-shots: note off does nothing; all notes off lets the tails ring (Panic in the window stops them)
        }

        void event (int type, float a, float b, float)
        {
            const int pad = (int) a;
            switch (type)
            {
                case evPlay:  if (pad >= 0 && pad < kPads) eng.trigger (pad, std::clamp ((double) b, 0.05, 1.0), seedRng.u32() | 1u, pos); break;
                case evPanic: eng.panic(); break;
                default: break;
            }
        }

        inline void process (double, double, double* out)
        {
            for (int c = 0; c < kMaxCh; ++c) out[c] = eng.outBlk[pos][c];   // unused speakers are 0 from the engine
            if (++pos >= kBlk) render();
        }

        void fillView (View& v) const
        {
            v.v = cache;
            for (int c = 0; c < kMaxCh; ++c) v.v.peak[c] = pkHold[c];
            v.v.gr = grHold;
            v.lastPad = eng.lastPad; v.hits = eng.hits; v.bpm = eng.bpm;
            fresh = true;
        }

        // ---------- the pads: the window's side (message thread; every call takes the lock) ----------
        std::string saveExtra() const { std::lock_guard<std::mutex> g (ui.m); return bankToText (ui.bank); }
        bool loadExtra (const std::string& s)
        {
            Bank b = factoryBank();
            if (! bankFromText (s, b)) return true;     // nothing of ours: keep the pads
            std::lock_guard<std::mutex> g (ui.m);
            ui.undo.clear(); ui.redo.clear();
            setLocked (b);
            ui.loadedAt = std::chrono::steady_clock::now();
            return true;
        }
        // a factory preset was chosen (message thread): its kit replaces the pads, one step of undo. A host that sets
        // the program while it restores a session (just before or after the state) leaves the saved pads alone.
        void presetApplied (int index)
        {
            if (index < 0 || index >= kNumKits) return;
            {
                std::lock_guard<std::mutex> g (ui.m);
                if (std::chrono::steady_clock::now() - ui.loadedAt < std::chrono::milliseconds (1500)) return;
            }
            uiEdit (kitBank (index), true);
        }
        Bank uiBank() const { std::lock_guard<std::mutex> g (ui.m); return ui.bank; }
        unsigned uiRev() const { return ui.rev.load(); }
        // a change from the window; snapshot: the start of a new step for undo (a knob drag is one step)
        void uiEdit (const Bank& b, bool snapshot) const
        {
            std::lock_guard<std::mutex> g (ui.m);
            if (snapshot)
            {
                ui.undo.push_back (bankToText (ui.bank));
                if ((int) ui.undo.size() > kUndoSteps) ui.undo.erase (ui.undo.begin());
                ui.redo.clear();
            }
            setLocked (b);
        }
        bool uiUndo() const { return step (ui.undo, ui.redo); }
        bool uiRedo() const { return step (ui.redo, ui.undo); }
        bool canUndo() const { std::lock_guard<std::mutex> g (ui.m); return ! ui.undo.empty(); }
        bool canRedo() const { std::lock_guard<std::mutex> g (ui.m); return ! ui.redo.empty(); }
        // a bank file (.forged): false if the text is not one
        bool uiLoadText (const std::string& s) const
        {
            Bank b = factoryBank();
            if (! bankFromText (s, b)) return false;
            uiEdit (b, true);
            return true;
        }

        const Engine& engine() const { return eng; }   // for tests
        Engine& engine() { return eng; }

    private:
        Engine eng;
        double rate = 48000.0, velSens = 0.7;
        bool notesOnly = false;
        int pos = 0;
        Rng seedRng { 0x9e3779b9u };
        fgd::View cache;
        float pkHold[kMaxCh] {}; float grHold = 1.0f;
        mutable bool fresh = false;

        struct UiSide
        {
            std::mutex m;
            Bank bank = factoryBank();
            std::atomic<unsigned> rev { 1 };
            std::chrono::steady_clock::time_point loadedAt {};   // the last session restore (loadExtra)
            std::vector<std::string> undo, redo;
            TripleBuffer<Bank> pub;
        };
        mutable UiSide ui;

        void setLocked (const Bank& b) const
        {
            ui.bank = b; ++ui.rev;
            ui.pub.writeSlot() = b; ui.pub.publish();
        }
        bool step (std::vector<std::string>& from, std::vector<std::string>& to) const
        {
            std::lock_guard<std::mutex> g (ui.m);
            if (from.empty()) return false;
            Bank b = factoryBank();
            const std::string s = from.back(); from.pop_back();
            if (! bankFromText (s, b)) return false;
            to.push_back (bankToText (ui.bank));
            setLocked (b);
            return true;
        }

        void render()
        {
            eng.block (kBlk);
            // the meters: the engine's per-block peak, held and decayed here so a 120 Hz view never misses a hit
            fgd::View now; eng.fillView (now);
            if (fresh) { for (auto& pk : pkHold) pk *= 0.8f; grHold = 1.0f - (1.0f - grHold) * 0.8f; fresh = false; }
            for (int c = 0; c < kMaxCh; ++c) pkHold[c] = std::max (pkHold[c], now.peak[c]);
            grHold = std::min (grHold, now.gr);
            cache = now;
            pos = 0;
        }
    };
}
