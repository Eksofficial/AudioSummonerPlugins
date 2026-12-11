#pragma once

// Forged's kit engine: ForgedEngine.h behind the Summoner Kit's Dsp contract.
//  - The engine renders 32 samples at a time; process() hands them out one frame (8 speaker slots) at a time. A pad
//    starts at the next 32-sample block (under 1 ms at 44.1 kHz and up).
//  - MIDI: notes 36 to 51 play the sixteen pads (the same sixteen again every 16 notes above and below), any channel,
//    with velocity scaled by the Velocity control.
//  - The output follows the track: stereo (binaural is taken as stereo), 5.1 or 7.1. The kit's LFE Send feeds the sub.
//  - The sixteen pads are engine state of their own: saved with the session (saveExtra), edited from the window by
//    events, kept when a preset changes.

#include <algorithm>
#include <atomic>
#include <string>
#include "SkSpatial.h"
#include "ForgedEngine.h"
#include "ForgedParams.h"

namespace fgd
{
    class Dsp
    {
    public:
        // events from the window (SkProcessor::postEvent), applied on the audio thread
        //  evPlay (pad, velocity 0..1)    evPanic    evSet (pad, field code, value)    evLayers (pad, count)
        //  evFactory (pad, or -1 for all)  evCopy (from pad, to pad)
        enum Event { evPlay = 1, evPanic, evSet, evLayers, evFactory, evCopy };
        // field codes for evSet: layer * kFieldsPerLayer + field; pad-wide fields from kPadField
        enum Field { fType = 0, fMode, fOn, fLevel, fDelay, fPitch, fAz, fSpread, fMove, fSend, fKnob0, kFieldsPerLayer = fKnob0 + kMaxKnobs };
        static constexpr int kPadField = kLayers * kFieldsPerLayer;   // + 0: Variation

        struct ForgedView
        {
            fgd::View v;            // meters, voices on the speaker ring
            Bank bank;              // the pads as the engine has them
            unsigned bankRev = 0;   // goes up when the pads change from outside the window (a restore, a reset)
            int lastPad = -1; unsigned hits = 0;
        };
        using View = ForgedView;

        Dsp() = default;
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine from the kit's clean copy with `dsp = pristine`: clear the sound and take
        // the clean copy's random state, keep the pads and settings, allocate nothing.
        Dsp& operator= (const Dsp& o)
        {
            if (this != &o) { eng.reset(); seedRng = o.seedRng; pos = kBlk; }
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
            eng.reset(); pos = kBlk;
            for (auto& pk : pkHold) pk = 0.0f;
            grHold = 1.0f;
        }
        void regenerate (unsigned int seed) { seedRng = Rng (seed ? seed : 0x9e3779b9u); }
        void setOutput (sk::OutMode m, double lfe)
        {
            eng.setFormat (m == sk::OutMode::surround71 ? 2 : m == sk::OutMode::surround51 ? 1 : 0);
            eng.p.lfe = std::clamp (lfe, 0.0, 1.0);
        }
        void command (int) {}
        int getLatencySamples() const { return eng.latency(); }

        void setParams (const float* v)
        {
            if (extraReady.load (std::memory_order_acquire)) { eng.bank = staged; ++bankRev; extraReady.store (false, std::memory_order_release); }
            auto& p = eng.p;
            p.rv = v[pReverb] / 100.0; p.size = v[pSize] / 100.0; p.pre = v[pPre] / 100.0;
            p.tmix = v[pTexMix] / 100.0; p.tdrive = v[pTexDrive] / 100.0; p.ttime = v[pTexTime] / 100.0;
            p.tfb = v[pTexFb] / 100.0; p.tmotion = v[pTexMotion] / 100.0; p.ttone = v[pTexTone] / 100.0;
            p.smash = v[pSmash] / 100.0; p.glue = v[pGlue] / 100.0; p.drive = v[pDrive] / 100.0; p.width = v[pWidth] / 100.0;
            p.cut = v[pCut] / 100.0; p.grit = v[pGrit] / 100.0; p.vol = v[pVolume] / 100.0;
            velSens = v[pVelocity] / 100.0;
            eng.update();
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            if (type == 1 && d2 > 0)
            {
                const double vel = 1.0 - velSens * (1.0 - d2 / 127.0);
                eng.trigger ((((d1 - 36) % kPads) + kPads) % kPads, vel, seedRng.u32() | 1u);
            }
            // one-shots: note off does nothing; all notes off lets the tails ring (Panic in the window stops them)
        }

        void event (int type, float a, float b, float c)
        {
            const int pad = (int) a;
            switch (type)
            {
                case evPlay:    if (pad >= 0 && pad < kPads) eng.trigger (pad, std::clamp ((double) b, 0.05, 1.0), seedRng.u32() | 1u); break;
                case evPanic:   eng.panic(); break;
                case evSet:     if (pad >= 0 && pad < kPads) setField (eng.bank.pads[pad], (int) b, c); break;
                case evLayers:  if (pad >= 0 && pad < kPads) eng.bank.pads[pad].n = std::clamp ((int) b, 1, kLayers); break;
                case evFactory:
                {
                    const Bank f = factoryBank();
                    if (pad < 0) eng.bank = f; else if (pad < kPads) eng.bank.pads[pad] = f.pads[pad];
                    ++bankRev;
                    break;
                }
                case evCopy:
                {
                    const int to = (int) b;
                    if (pad >= 0 && pad < kPads && to >= 0 && to < kPads && to != pad) { eng.bank.pads[to] = eng.bank.pads[pad]; ++bankRev; }
                    break;
                }
                default: break;
            }
        }

        // applies one window edit to a pad (also used by the window on its own copy, so both agree)
        static void setField (Pad& P, int code, float value)
        {
            if (code == kPadField) { P.vary = std::clamp (value, 0.0f, 1.0f); return; }
            const int l = code / kFieldsPerLayer, f = code % kFieldsPerLayer;
            if (l < 0 || l >= kLayers) return;
            Layer& L = P.L[l];
            switch (f)
            {
                case fType:   { const int t = std::clamp ((int) value, 0, kNumTypes - 1); if (t != L.type) { L.type = t; L.mode = 0; L.defaults(); } break; }
                case fMode:   L.mode = std::clamp ((int) value, 0, typeInfo (L.type).nModes - 1); break;
                case fOn:     L.on = value > 0.5f; break;
                case fLevel:  L.lvl = std::clamp (value, 0.0f, 1.5f); break;
                case fDelay:  L.dly = std::clamp (value, 0.0f, 2000.0f); break;
                case fPitch:  L.pitch = std::clamp (value, -24.0f, 24.0f); break;
                case fAz:     L.az = (float) wrapDeg (value); break;
                case fSpread: L.spread = std::clamp (value, 0.0f, 1.0f); break;
                case fMove:   L.move = std::clamp ((int) value, 0, kNumMoves - 1); break;
                case fSend:   L.send = std::clamp (value, 0.0f, 1.0f); break;
                default:      if (f >= fKnob0 && f < fKnob0 + kMaxKnobs) L.p[f - fKnob0] = std::clamp (value, 0.0f, 1.0f); break;
            }
        }

        inline void process (double, double, double* out)
        {
            if (pos >= kBlk) render();
            for (int c = 0; c < kMaxCh; ++c) out[c] = eng.outBlk[pos][c];   // unused speakers are 0 from the engine
            ++pos;
        }

        void fillView (View& v) const
        {
            v.v = cache;
            for (int c = 0; c < kMaxCh; ++c) v.v.peak[c] = pkHold[c];
            v.v.gr = grHold;
            v.bank = eng.bank; v.bankRev = bankRev; v.lastPad = eng.lastPad; v.hits = eng.hits;
            fresh = true;
        }

        std::string saveExtra() const { return bankToText (eng.bank); }
        bool loadExtra (const std::string& s)
        {
            if (extraReady.load (std::memory_order_acquire)) return false;   // the last one is still waiting
            Bank b = factoryBank();
            if (! bankFromText (s, b)) return true;                         // nothing of ours: keep the pads
            staged = b;
            extraReady.store (true, std::memory_order_release);
            return true;
        }

        const Engine& engine() const { return eng; }   // for tests
        Engine& engine() { return eng; }

    private:
        Engine eng;
        double rate = 48000.0, velSens = 0.7;
        int pos = kBlk;
        Rng seedRng { 0x9e3779b9u };
        std::atomic<bool> extraReady { false };
        Bank staged;
        unsigned bankRev = 1;
        fgd::View cache;
        float pkHold[kMaxCh] {}; float grHold = 1.0f;
        mutable bool fresh = false;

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
