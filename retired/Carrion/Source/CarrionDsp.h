#pragma once

// Carrion's kit engine: CarrionEngine.h behind the Summoner Kit's Dsp contract.
//  - The engine renders 32 samples at a time; process() hands them out one frame (8 speaker slots) at a time.
//  - Every trigger (MIDI or the window) is queued for the sample 32 frames after it arrived, so a pad starts on its
//    exact sample whatever the host's block size; the 32 samples are part of the latency the host is told about.
//  - MIDI: notes 36 to 51 play the sixteen pads (the same sixteen again every 16 notes above and below), any
//    channel, with velocity scaled by the Velocity control. A loop (Hover, Glide, Scramble, Slither, Skitter, Rattle)
//    sounds while the note is held; note off stops it and starts its release action (a Hover lands).
//  - The output follows the track: stereo (binaural is taken as stereo), 5.1 or 7.1. The kit's LFE Send feeds the sub.
//  - The sixteen pads are the window's: it owns the bank (with undo and redo), saves it with the session (saveExtra)
//    and hands each change to the audio thread whole (a triple buffer: no lock and no queue on the audio side). A
//    restore (loadExtra) sets the window's bank the same way, so what is saved is always what the window shows, even
//    for edits made while the host is stopped. Presets change the master section only and leave the pads alone.

#include <algorithm>
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "SkSpatial.h"
#include "CarrionEngine.h"
#include "CarrionParams.h"

namespace crn
{
    class Dsp
    {
    public:
        // events from the window (SkProcessor::postEvent), applied on the audio thread
        //  evPlay (pad, velocity 0..1): starts the pad, held     evRelease (pad): lets it go     evPanic: silence
        enum Event { evPlay = 1, evRelease, evPanic };
        // field codes for setField: layer * kFields + field
        enum Field { fBody = 0, fKind, fAction, fRel, fMove, fOn, fSize, fEffort, fWeight, fWet, fDist, fVary, fLevel, fPitch, fDelay, fAz, kFields };

        struct CarrionView
        {
            crn::View v;            // meters, voices on the speaker ring
            int lastPad = -1; unsigned hits = 0;
            unsigned held = 0;      // pads with a loop held down (bit per pad)
            double sampleRate = 48000.0;
        };
        using View = CarrionView;

        Dsp() : eng (std::make_unique<Engine>()) { ui.pub.writeSlot() = ui.bank; ui.pub.publish(); }
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine from the kit's clean copy with `dsp = pristine`: clear the sound and take
        // the clean copy's random state, keep the pads and settings, allocate nothing.
        Dsp& operator= (const Dsp& o)
        {
            if (this != &o) { eng->reset(); seedRng = o.seedRng; nq = 0; held = 0; pos = kBlk; }
            return *this;
        }

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0;
            eng->prepare (rate);
            reset();
        }
        void reset()
        {
            eng->reset(); pos = kBlk; frame = 0; nq = 0; held = 0;
            for (auto& pk : pkHold) pk = 0.0f;
            grHold = 1.0f;
        }
        void regenerate (unsigned int seed) { seedRng = Rng (seed ? seed : 0x9e3779b9u); }
        void setOutput (sk::OutMode m, double lfe)
        {
            eng->setFormat (m == sk::OutMode::surround71 ? 2 : m == sk::OutMode::surround51 ? 1 : 0);
            eng->p.lfe = std::clamp (lfe, 0.0, 1.0);
        }
        void command (int) {}
        int getLatencySamples() const { return eng->latency(); }

        void setParams (const float* v)
        {
            Master& p = eng->p;
            p.hall = v[pHall] / 100.0; p.hsize = v[pHallSize] / 100.0; p.drive = v[pDrive] / 100.0; p.tone = v[pTone] / 100.0;
            p.cut = v[pCut] / 100.0; p.width = v[pWidth] / 100.0; p.vol = v[pVolume] / 100.0;
            p.weight = v[pHeft] / 100.0; p.smash = v[pSmash] / 100.0; p.punch = v[pPunch] / 100.0;
            velSens = v[pVelocity] / 100.0;
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            if (type == 1 && d2 > 0)
            {
                const double vel = 1.0 - velSens * (1.0 - std::clamp (d2, 1, 127) / 127.0);
                push ({ Q::kOn, ((((d1 - 36) % kPads) + kPads) % kPads), d1, vel });
            }
            else if (type == 2 || (type == 1 && d2 <= 0)) push ({ Q::kOff, -1, d1, 0.0 });
            else if (type == 3) push ({ Q::kAllOff, -1, -1, 0.0 });
        }

        void event (int type, float a, float b, float)
        {
            const int pad = (int) a;
            switch (type)
            {
                case evPlay:    if (pad >= 0 && pad < kPads) push ({ Q::kOn, pad, 128 + pad, std::clamp ((double) b, 0.05, 1.0) }); break;
                case evRelease: if (pad >= 0 && pad < kPads) push ({ Q::kOff, -1, 128 + pad, 0.0 }); break;
                case evPanic:   nq = 0; eng->panic(); held = 0; break;
                default: break;
            }
        }

        // applies one window edit to a pad (also used by the window on its own copy, so both agree)
        static void setField (Pad& P, int code, float value)
        {
            const int l = code / kFields, f = code % kFields;
            if (l < 0 || l >= kLayers || ! std::isfinite (value)) return;
            Layer& L = P.L[l];
            const auto& B = bodyInfo (L.body);
            switch (f)
            {
                case fBody:   { const int b = std::clamp ((int) value, 0, kNumBodies - 1); if (b != L.body) { L.body = b; L.kind = 0; L.action = 0; L.defaults(); } break; }
                case fKind:   L.kind = std::clamp ((int) value, 0, B.nKinds - 1); break;
                case fAction:
                {
                    L.action = std::clamp ((int) value, 0, B.nActions - 1);
                    L.rel = L.loop() ? B.release[L.action] : -1;
                    break;
                }
                case fRel:
                {
                    const int r = (int) value;
                    L.rel = (L.loop() && r >= 0 && r < B.nActions && ! isLoop (L.body, r)) ? r : -1;
                    break;
                }
                case fMove:   L.move = std::clamp ((int) value, 0, kNumMoves - 1); break;
                case fOn:     L.on = value > 0.5f; break;
                case fSize:   L.size = std::clamp (value, 0.0f, 1.0f); break;
                case fEffort: L.effort = std::clamp (value, 0.0f, 1.0f); break;
                case fWeight: L.weight = std::clamp (value, 0.0f, 1.0f); break;
                case fWet:    L.wet = std::clamp (value, 0.0f, 1.0f); break;
                case fDist:   L.dist = std::clamp (value, 0.0f, 1.0f); break;
                case fVary:   L.vary = std::clamp (value, 0.0f, 1.0f); break;
                case fLevel:  L.lvl = std::clamp (value, 0.0f, 1.5f); break;
                case fPitch:  L.pitch = std::clamp (value, -12.0f, 12.0f); break;
                case fDelay:  L.dly = std::clamp (value, 0.0f, 2000.0f); break;
                case fAz:     L.az = (float) wrapDeg (value); break;
                default: break;
            }
        }
        static void setLayers (Pad& P, int n)
        {
            n = std::clamp (n, 1, kLayers);
            for (int i = P.n; i < n; ++i) { P.L[i] = Layer(); P.L[i].defaults(); }   // a new layer starts from the defaults
            P.n = n;
        }

        inline void process (double, double, double* out)
        {
            if (pos >= kBlk) render();
            for (int c = 0; c < kMaxCh; ++c) out[c] = eng->outBlk[pos][c];   // unused speakers are 0 from the engine
            ++pos; ++frame;
        }

        void fillView (View& v) const
        {
            eng->fillView (v.v);
            for (int c = 0; c < kMaxCh; ++c) v.v.peak[c] = pkHold[c];
            v.v.gr = grHold;
            v.lastPad = eng->lastPad; v.hits = eng->hits; v.held = held;
            v.sampleRate = rate;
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
            return true;
        }
        Bank uiBank() const { std::lock_guard<std::mutex> g (ui.m); return ui.bank; }
        unsigned uiRev() const { return ui.rev.load(); }
        // a change from the window; snapshot: the start of a new undo step (a knob drag is one step)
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
        // a bank file (.carrion): false if the text is not one
        bool uiLoadText (const std::string& s) const
        {
            Bank b = factoryBank();
            if (! bankFromText (s, b)) return false;
            uiEdit (b, true);
            return true;
        }

        const Engine& engine() const { return *eng; }   // for tests
        Engine& engine() { return *eng; }

    private:
        struct Q { enum Kind { kOn, kOff, kAllOff }; int kind; int pad; int note; double vel; long long at = 0; };
        std::unique_ptr<Engine> eng;
        double rate = 48000.0, velSens = 0.7;
        int pos = kBlk;
        long long frame = 0;            // the next frame to leave process()
        Q q[256]; int nq = 0;
        unsigned held = 0;
        Rng seedRng { 0x9e3779b9u };
        static constexpr int kUndoSteps = 64;
        struct UiSide
        {
            std::mutex m;
            Bank bank = factoryBank();
            std::atomic<unsigned> rev { 1 };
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
        float pkHold[kMaxCh] {}; float grHold = 1.0f;
        mutable bool fresh = false;

        void push (Q e)
        {
            e.at = frame + kBlk;   // every event lands 32 frames later, on its own sample
            if (nq < 256) q[nq++] = e;
        }

        void render()
        {
            if (ui.pub.take()) eng->bank = ui.pub.frontSlot();   // the window's newest pads
            // the block about to be rendered starts at `frame`; take the events that fall in it, in order
            const long long start = frame;
            int keep = 0;
            for (int i = 0; i < nq; ++i)
            {
                Q& e = q[i];
                if (e.at >= start + kBlk) { q[keep++] = e; continue; }
                const int off = (int) std::clamp (e.at - start, 0LL, (long long) kBlk - 1);
                if (e.kind == Q::kOn)
                {
                    eng->trigger (e.pad, e.vel, seedRng.u32() | 1u, off, e.note);
                    if (eng->bank.pads[e.pad].hasLoop()) held |= 1u << e.pad;
                }
                else if (e.kind == Q::kOff)
                {
                    eng->release (e.note, off);
                    const int pad = e.note >= 128 ? e.note - 128 : ((((e.note - 36) % kPads) + kPads) % kPads);
                    if (pad >= 0 && pad < kPads) held &= ~(1u << pad);
                }
                else { eng->releaseAll (off); held = 0; }
            }
            nq = keep;
            eng->block();
            // the meters: the engine's per-block peak, held and decayed here so a 60 Hz view never misses a hit
            crn::View now; eng->fillView (now); eng->clearMeters();
            if (fresh) { for (auto& pk : pkHold) pk *= 0.8f; grHold = 1.0f - (1.0f - grHold) * 0.8f; fresh = false; }
            for (int c = 0; c < kMaxCh; ++c) pkHold[c] = std::max (pkHold[c], now.peak[c]);
            grHold = std::min (grHold, now.gr);
            pos = 0;
        }
    };
}
