#pragma once

// Pestilence's kit engine: PestilenceEngine.h behind the Summoner Kit's Dsp contract.
//  - The engine renders 32 samples at a time; process() hands them out one frame (8 speaker slots) at a time, so
//    the sound does not depend on the host's block size.
//  - Run: Off (only while a note or Hold is held), With host (while the host plays), Always.
//  - MIDI (any channel): notes 36 to 39 fire the actions (C1 Scatter, C#1 Swarm passes, D1 Gather, D#1 Burst out of
//    a hole), their velocity setting how hard; any note from 40 (E1) up holds the swarm running, its velocity an
//    Agitation burst; the mod wheel (CC 1) adds Agitation while it is up.
//  - The output follows the track: stereo, binaural (Headphones), 5.1 or 7.1; the kit's LFE Send feeds the sub.
//  - The swarm follows the Seed parameter, not the kit's reroll, so a session and its renders always match.

#include <algorithm>
#include "PestilenceEngine.h"
#include "PestilenceParams.h"

namespace pst
{
    constexpr int kNoteScatter = 36, kNoteHoldFrom = 40;

    inline Settings settingsFrom (const float* v)
    {
        Settings s;
        s.kindA = clampv ((int) std::lround (v[pKindA]), 0, kNumKinds - 1);
        s.kindB = clampv ((int) std::lround (v[pKindB]), 0, kNumKinds - 1);
        s.blend = clampv ((double) v[pBlend] / 100.0, 0.0, 1.0);
        s.count = clampv ((int) std::lround (v[pCount]), 1, kMaxAgents);
        s.agit = clampv ((double) v[pAgitation] / 100.0, 0.0, 1.0);
        s.behav = clampv ((int) std::lround (v[pBehaviour]), 0, kNumBehaviours - 1);
        s.dist = clampv ((double) v[pDistance], 0.3, 30.0);
        s.spread = clampv ((double) v[pSpread], 0.2, 15.0);
        s.height = clampv ((double) v[pHeight], -1.5, 8.0);
        s.size = clampv ((double) v[pSize] / 100.0, 0.0, 1.0);
        s.speed = clampv ((double) v[pSpeed] / 100.0, 0.0, 1.0);
        s.surface = clampv ((int) std::lround (v[pSurface]), 0, kNumSurfaces - 1);
        s.room = clampv ((double) v[pRoom] / 100.0, 0.0, 1.0);
        s.seed = clampv ((int) std::lround (v[pSeed]), 1, 9999);
        s.vol = clampv ((double) v[pVolume] / 100.0, 0.0, 1.5);
        s.weight = clampv ((double) v[pHeft] / 100.0, 0.0, 1.0);
        s.smash = clampv ((double) v[pSmash] / 100.0, 0.0, 1.0);
        s.punch = clampv ((double) v[pPunch] / 100.0, 0.0, 1.0);
        return s;
    }

    class Dsp
    {
    public:
        enum Event { evAction = 1, evHold, evPanic };
        using View = pst::View;

        Dsp() = default;
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine from the kit's clean copy with `dsp = pristine`: start the swarm again
        // from its seed with the settings it has, allocating nothing
        Dsp& operator= (const Dsp& o)
        {
            if (this != &o) { eng.reset(); pos = kBlk; }
            return *this;
        }

        void prepare (double sr) { eng.prepare (sr); pos = kBlk; firstParams = true; }
        // the next setParams() builds the swarm again from the settings it brings (a reset before it would use old ones)
        void reset() { eng.reset(); pos = kBlk; held = 0; for (auto& h : down) h = false; hold = false; firstParams = true; }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode m, double lfe) { eng.setOutput (m, lfe); }
        void command (int) {}
        int getLatencySamples() const { return 0; }
        void setTransport (double, double, bool playing) { hostPlaying = playing; }

        void setParams (const float* v)
        {
            bool same = ! firstParams;
            for (int i = 0; i < kNumParams && same; ++i) same = v[i] == last[i];
            if (same) return;
            for (int i = 0; i < kNumParams; ++i) last[i] = v[i];
            const Settings st = settingsFrom (v);
            const bool newSeed = ! firstParams && st.seed != eng.s.seed;
            eng.s = st;
            run = clampv ((int) std::lround (v[pRun]), 0, 2);
            if (firstParams) { eng.reset(); firstParams = false; }
            else if (newSeed) eng.reseedDue = true;   // dip, new swarm, back up
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            if (type == 1 && d2 > 0)
            {
                const double vel = clampv (d2 / 127.0, 0.0, 1.0);
                if (d1 >= kNoteScatter && d1 < kNoteScatter + kNumActions) { eng.fire (d1 - kNoteScatter, 0.5 + 0.5 * vel); return; }
                if (d1 >= kNoteHoldFrom && d1 < 128)
                {
                    if (! down[d1]) { down[d1] = true; ++held; }
                    eng.boost = std::max (eng.boost, 0.6 * vel * vel);
                }
            }
            else if (type == 2 || (type == 1 && d2 == 0))
            {
                if (d1 >= kNoteHoldFrom && d1 < 128 && down[d1]) { down[d1] = false; held = std::max (0, held - 1); }
            }
            else if (type == 3) { for (auto& h : down) h = false; held = 0; }
            else if (type == 4 && d1 == 1) eng.ccAg = clampv (d2 / 127.0, 0.0, 1.0) * 0.5;
        }

        void event (int type, float a, float b, float)
        {
            switch (type)
            {
                case evAction: eng.fire ((int) a, clampv ((double) b, 0.1, 1.5)); break;
                case evHold:   hold = a > 0.5f; break;
                case evPanic:  hold = false; held = 0; for (auto& h : down) h = false; eng.aType = -1; eng.boost = 0.0; eng.gateOpen = false; break;
                default: break;
            }
        }

        inline void process (double, double, double* out)
        {
            if (pos >= kBlk)
            {
                eng.gateOpen = run == 2 || (run == 1 && hostPlaying) || held > 0 || hold || eng.aType >= 0;
                eng.block (kBlk);
                pos = 0;
            }
            for (int c = 0; c < kMaxCh; ++c) out[c] = eng.outBlk[pos][c];
            ++pos;
        }

        void fillView (View& v) { eng.fillView (v); v.hold = hold; v.notesHeld = held; v.running = eng.gateOpen; }

        const Engine& engine() const { return eng; }   // for tests
        Engine& engine() { return eng; }
        bool running() const { return eng.gateOpen; }

    private:
        Engine eng;
        int pos = kBlk, run = 1, held = 0;
        bool hostPlaying = false, hold = false, firstParams = true;
        bool down[128] {};
        float last[kNumParams] {};
    };
}
