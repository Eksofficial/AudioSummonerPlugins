#pragma once

// Conflagration engine as the kit sees it (plain C++, no JUCE): the graph, the host Slots, the output level, the patch as saved state.
//
// The graph lives behind a shared pointer: the editor edits it on the message thread (the graph is built for that), and the
// kit's "Lock Randomness" restart (dsp = *pristine) keeps it, as the patch is not a random thing.

#include "SkSpatial.h"
#include "ConflagrationParams.h"
#include "ConflagrationRack.h"
#include "ConflagrationStarters.h"
#include "ConflagrationMatch.h"
#include "ConflagrationMotion.h"
#include <atomic>

namespace cfl
{
    class Dsp
    {
    public:
        struct View { float level = 0.0f, input = 0.0f, burnPos = 0.0f, burnLeft = 0.0f; int version = 0, latency = 0, match = 0; bool seconds = false; };
        enum Command { cmdStrike = 0, cmdPutOut = 1 };

        Dsp() : sh (std::make_shared<Graph>()) {}
        Dsp (const Dsp&) = default;
        Dsp& operator= (const Dsp& o) { if (this != &o) { bpm = o.bpm; sh->restart(); match = o.match; motion = o.motion; motion.reset(); mode = o.mode; reset(); } sinceBlock = 0; return *this; }   // the patch stays; its modules start over, so a locked play repeats

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            sh->prepare (sr);
            for (sk::Limiter* q : { &lim, &limC, &limS, &limR })                                                                              // the brickwall: 1.5 ms of look-ahead in all, 1 dB under full scale between the samples too
            { q->prepare (sr, 1000.0 * (std::round (0.0015 * sr) - 16.0) / sr, 120.0, true); q->preciseTruePeak(); q->setCeiling (0.89); }     // (the exact peak reading takes 16 samples of the 1.5 ms, so the latency is what it always was)
            if (! started) { started = true; if (sh->moduleCount() == 0) { loadStarter (*sh, defaultStarter()); sh->clearHistory(); } }
            unsigned need = 1024; while ((int) need < maxLatencySamples() + 1024) need <<= 1;
            dry.assign (need, { 0.0, 0.0 }); dryW = 0; mix = mixTo = 1.0; mixK = 1.0 - std::exp (-1.0 / (0.01 * sr));
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            gain = 1.0; hotGain = -1.0; match.prepare (sr); motion.prepare (sr);
        }
        void reset() { level = 0.0; std::fill (dry.begin(), dry.end(), std::array<double, 2> { 0.0, 0.0 }); lim.reset(); limC.reset(); limS.reset(); limR.reset(); }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode m, double) { outMode = m; }
        void command (int c) { if (c == cmdStrike) match.strike(); else if (c == cmdPutOut) match.cool(); }
        void setMeter (double barStartPpq, double quartersPerBar) { barStart = barStartPpq; barLength = quartersPerBar > 0.0 ? quartersPerBar : 4.0; }   // before setTransport
        void setTransport (double b, double q, bool playing_) { bpm = b > 1.0 ? b : 120.0; ppqBlock = q; playing = playing_; sinceBlock = 0; }
        int getLatencySamples() const { return sh->latency() + lim.latency(); }
        int maxLatencySamples() const { return 16384; }

        void setParams (const float* v)
        {
            gain = sk::dbToLin (v[pLevel]); levelDb = v[pLevel];
            sh->applySlots (v);
            hand = std::clamp ((double) v[pFire] * 0.01, 0.0, 1.0);
            match.setLength ((int) std::lround (v[pLength])); match.setThen ((int) std::lround (v[pThen])); strikeOn = v[pStrike] > 0.5f;
            mixTo = std::clamp ((double) v[pMix] * 0.01, 0.0, 1.0);
            const int was = mode; mode = (int) std::lround (v[pMode]);
            if (mode != was && ! Motion::triggered (mode)) match.cool();
            match.setWays (mode == Motion::gate, mode == Motion::gate, v[pBack] > 0.5f, v[pRepeat] > 0.5f);
            motion.set ((int) std::lround (v[pRate]), (int) std::lround (v[pShape]), v[pReach] * 0.01, v[pSens] * 0.01, v[pAttack], v[pRelease]);
            sh->setTails (v[pTails] > 0.5f || mode == Motion::lfo || mode == Motion::follower);   // (a fire that keeps falling must not cut the echoes every time)
        }

        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            Context c; c.sr = sr; c.inL = inL; c.inR = inR; c.bpm = bpm; c.playing = playing;
            c.ppq = ppqBlock + (playing ? (double) sinceBlock * bpm / 60.0 / sr : 0.0);
            if (sinceBlock == 0) { match.setSwitch (strikeOn && Motion::triggered (mode), playing); if (newPreset != nullptr && newPreset->exchange (false)) match.cool(); }
            const double struck = match.tick (bpm, playing, c.ppq, barStart, barLength);
            sh->setFire ((float) (Motion::triggered (mode) ? std::max (hand, struck) : motion.tick (mode, hand, inL, inR, bpm, playing, c.ppq, barLength)));
            ++sinceBlock;
            double l, r; sh->process (c, l, r);
            // the stereo Outs and, if the patch has a Nave, its eight channels, added
            double v[8] = { l, r, 0, 0, 0, 0, 0, 0 };
            if (sh->hasMulti()) { const double* mm = sh->multiOut(); for (int k = 0; k < 8; ++k) v[k] += mm[k]; }
            // Mix: the sound that came in, held back as long as the patch takes. At 100 % nothing is added and nothing is changed.
            if (! dry.empty()) { dry[dryW & (dry.size() - 1)] = { inL, inR }; ++dryW; }
            const double flame = sh->fire(), mixHot = sh->mixHot(), outHot = sh->outHot();                          // Mix and Output follow the fire where the patch says so
            const double mixAim = mixHot >= 0.0 ? mixTo + (mixHot - mixTo) * flame : mixTo;
            if (mix != mixAim) { mix += (mixAim - mix) * mixK; if (std::abs (mixAim - mix) < 1.0e-5) mix = mixAim; }
            if (mix < 1.0 && ! dry.empty())
            {
                const auto& d = dry[(dryW - 1 - (size_t) std::min (sh->latency(), maxLatencySamples())) & (dry.size() - 1)];
                for (double& x : v) x *= mix;
                v[0] += d[0] * (1.0 - mix); v[1] += d[1] * (1.0 - mix);
            }
            inLevel = std::max (inLevel * 0.9999, std::max (std::abs (inL), std::abs (inR)));
            double level0 = gain;
            if (outHot > Graph::kNoHot || hotGain >= 0.0)
            {
                const bool on = outHot > Graph::kNoHot && flame > 0.0;
                const double aim = on ? sk::dbToLin (levelDb + (outHot - levelDb) * flame) : gain;
                if (hotGain < 0.0) hotGain = gain;
                hotGain += (aim - hotGain) * mixK; level0 = hotGain;
                if (! on && std::abs (gain - hotGain) < 1.0e-5) { hotGain = -1.0; level0 = gain; }
            }
            const double out0 = level0 * match.gain();
            for (double& d : v) { d *= out0; if (! std::isfinite (d)) d = 0.0; }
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

        void fillView (View& v) const { v.level = (float) std::min (1.0, level * 1.5); v.version = sh->patchVersion(); v.latency = sh->latency(); v.input = (float) inLevel; v.match = match.now(); v.burnPos = (float) match.place(); v.burnLeft = (float) match.remaining(); v.seconds = match.inSeconds(); }

        // a factory preset is a starter patch
        void presetApplied (int index) { started = true; newPreset->store (true); loadStarter (*sh, index); }                      // (one step of undo)

        // has the patch changed since preset `index` was chosen? (message thread; for the star by the preset's name)
        bool extraEdited (int index) const
        {
            if (index != plainFor) { auto g = std::make_unique<Graph>(); g->prepare (48000.0); loadStarter (*g, index); plain = g->saveText(); plainFor = index; }
            return sh->saveText() != plain;
        }

        // the patch, saved with the session
        std::string saveExtra() const { return sh->saveText(); }
        bool loadExtra (const std::string& s)
        {
            const bool first = ! started; started = true;
            sh->loadText (s, makeModule);
            if (first) sh->clearHistory();                                                                        // (nothing was there before: undo must not empty the patch)
            return true;
        }   // text that is not a patch leaves the patch alone

        // for the editor (message thread)
        Graph& graph() const { return *sh; }

    private:
        std::shared_ptr<Graph> sh;
        sk::Limiter lim, limC, limS, limR;
        sk::OutMode outMode = sk::OutMode::stereo;
        double sr = 48000.0, bpm = 120.0, ppqBlock = 0.0, gain = 1.0, level = 0.0, levelDb = 0.0, hotGain = -1.0;
        Match match; Motion motion; int mode = 0; double hand = 0.0, barStart = 0.0, barLength = 4.0; bool strikeOn = false;
        std::shared_ptr<std::atomic<bool>> newPreset = std::make_shared<std::atomic<bool>> (false);   // a new preset puts the match out
        bool playing = false, started = false;
        long long sinceBlock = 0;
        std::vector<std::array<double, 2>> dry; size_t dryW = 0; double mix = 1.0, mixTo = 1.0, mixK = 0.002, inLevel = 0.0;
        mutable std::string plain; mutable int plainFor = -1;
        std::array<float, kNumParams> prm {};
    };
}
