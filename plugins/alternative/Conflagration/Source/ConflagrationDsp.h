#pragma once

// Conflagration engine as the kit sees it (plain C++, no JUCE): the graph, the host Slots, the output level, the patch as saved state.
//
// The graph lives behind a shared pointer: the editor edits it on the message thread (the graph is built for that), and the
// kit's "Lock Randomness" restart (dsp = *pristine) keeps it, as the patch is not a random thing.

#include "SkSpatial.h"
#include "ConflagrationParams.h"
#include "ConflagrationRack.h"
#include "ConflagrationStarters.h"

namespace cfl
{
    class Dsp
    {
    public:
        struct View { float level = 0.0f; int version = 0, latency = 0; };

        Dsp() : sh (std::make_shared<Graph>()) {}
        Dsp (const Dsp&) = default;
        Dsp& operator= (const Dsp& o) { if (this != &o) { bpm = o.bpm; sh->restart(); reset(); } sinceBlock = 0; return *this; }   // the patch stays; its modules start over, so a locked play repeats

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            sh->prepare (sr);
            for (sk::Limiter* q : { &lim, &limC, &limS, &limR }) { q->prepare (sr, 1.5, 120.0, true); q->setCeiling (0.95); }                  // the brickwall: 1.5 ms of look-ahead, true-peak, -0.45 dBFS
            if (! started) { started = true; if (sh->moduleCount() == 0) loadStarter (*sh, defaultStarter()); }
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            gain = 1.0;
        }
        void reset() { level = 0.0; lim.reset(); limC.reset(); limS.reset(); limR.reset(); }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode m, double) { outMode = m; }
        void command (int) {}
        void setTransport (double b, double q, bool playing_) { bpm = b > 1.0 ? b : 120.0; ppqBlock = q; playing = playing_; sinceBlock = 0; }
        int getLatencySamples() const { return sh->latency() + lim.latency(); }
        int maxLatencySamples() const { return 16384; }

        void setParams (const float* v)
        {
            gain = sk::dbToLin (v[pLevel]);
            sh->applySlots (v);
        }

        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            Context c; c.sr = sr; c.inL = inL; c.inR = inR; c.bpm = bpm; c.playing = playing;
            c.ppq = ppqBlock + (playing ? (double) sinceBlock * bpm / 60.0 / sr : 0.0);
            ++sinceBlock;
            double l, r; sh->process (c, l, r);
            // the stereo Outs and, if the patch has a Nave, its eight channels, added
            double v[8] = { l, r, 0, 0, 0, 0, 0, 0 };
            if (sh->hasMulti()) { const double* mm = sh->multiOut(); for (int k = 0; k < 8; ++k) v[k] += mm[k]; }
            for (double& d : v) { d *= gain; if (! std::isfinite (d)) d = 0.0; }
            // a track with fewer channels than the Nave makes: fold what it lacks into what it has
            if (outMode == sk::OutMode::stereo || outMode == sk::OutMode::binaural)
            {
                v[0] += 0.7071 * v[2] + 0.7071 * v[4] + 0.5 * v[6]; v[1] += 0.7071 * v[2] + 0.7071 * v[5] + 0.5 * v[7];
                v[2] = v[3] = v[4] = v[5] = v[6] = v[7] = 0.0;
            }
            else if (outMode == sk::OutMode::surround51) { v[4] += 0.7071 * v[6]; v[5] += 0.7071 * v[7]; v[6] = v[7] = 0.0; }
            lim.process (v[0], v[1], v[0], v[1]);                                      // a global look-ahead brickwall: no patch gets past the ceiling, and the gain moves slowly
            if (outMode == sk::OutMode::surround51 || outMode == sk::OutMode::surround71)
            {
                limC.process (v[2], v[3], v[2], v[3]); limS.process (v[4], v[5], v[4], v[5]);
                if (outMode == sk::OutMode::surround71) limR.process (v[6], v[7], v[6], v[7]);
            }
            double pk = 0.0;
            for (int k = 0; k < 8; ++k)                                               // what slips past it (a very fast peak) is rounded, not clipped flat
            {
                const double a = std::abs (v[k]); pk = std::max (pk, a);
                if (a > 0.9) v[k] = (v[k] < 0 ? -1.0 : 1.0) * (0.9 + 0.1 * std::tanh ((a - 0.9) / 0.1));
                out[k] = v[k];
            }
            const double a = pk, b = 0.0;
            level = std::max (level * 0.9997, a + b);
        }

        void fillView (View& v) const { v.level = (float) std::min (1.0, level * 1.5); v.version = sh->patchVersion(); v.latency = sh->latency(); }

        // a factory preset is a starter patch
        void presetApplied (int index) { started = true; loadStarter (*sh, index); }

        // the patch, saved with the session
        std::string saveExtra() const { return sh->saveText(); }
        bool loadExtra (const std::string& s) { started = true; sh->loadText (s, makeModule); return true; }   // text that is not a patch leaves the patch alone

        // for the editor (message thread)
        Graph& graph() const { return *sh; }

    private:
        std::shared_ptr<Graph> sh;
        sk::Limiter lim, limC, limS, limR;
        sk::OutMode outMode = sk::OutMode::stereo;
        double sr = 48000.0, bpm = 120.0, ppqBlock = 0.0, gain = 1.0, level = 0.0;
        bool playing = false, started = false;
        long long sinceBlock = 0;
        std::array<float, kNumParams> prm {};
    };
}
