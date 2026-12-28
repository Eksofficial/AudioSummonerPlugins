#pragma once

// Aether DSP: the kit's wrapper round aether::Engine (plain C++).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "AetherParams.h"
#include "AetherEngine.h"
#include "AetherChord.h"
#include "AetherListen.h"
#include <array>
#include <cmath>
#include <cstring>

namespace aet
{
    class Dsp
    {
    public:
        struct View
        {
            float in = 0, out = 0;           // levels, 0..1
            float ratio = 1;                 // pitch ratio now (smoothed)
            float transient = 0;
            int latencyMs10 = 0, quality = 1, mode = 0;
            float voiceHz = 0;               // the tracked pitch (Voice, PSOLA, Formant Tracking), 0 when unvoiced
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            eng.prepare (sr);
            chord.prepare (sr);
            ear->prepare (sr);
            prm.fill (0.0f);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            apply();
            reset();
        }

        void reset() { eng.reset(); chord.reset(); inLvl = outLvl = 0.0; outGain = outGainT; }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double, double, bool) {}

        int getLatencySamples() const { return inChord ? chord.latency() : eng.latency(); }
        int maxLatencySamples() const { return std::max ((int) aether::Engine::kMaxN, chord.latency()); }

        void setParams (const float* v)
        {
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            apply();
        }

        // A safety stage, no latency: untouched up to -0.9 dBFS, then a smooth knee that never passes 0 dBFS (Weight and Punch can add level
        // above a hot input). Only the peaks above 0.9 are bent.
        static inline double safe (double x)
        {
            const double a = std::abs (x);
            if (a <= 0.9) return x;
            const double y = 0.9 + 0.1 * std::tanh ((a - 0.9) * 10.0);
            return x < 0.0 ? -y : y;
        }

        inline void process (double inL, double inR, double* out)
        {
            ear->push ((float) inL, (float) inR);      // for Listen
            float a = 0.0f, b = 0.0f;
            if (inChord) chord.process ((float) inL, (float) inR, a, b);
            else eng.process ((float) inL, (float) inR, a, b);
            outGain += (outGainT - outGain) * 0.002;
            const double yl = std::isfinite (a) ? safe (a * outGain) : 0.0, yr = std::isfinite (b) ? safe (b * outGain) : 0.0;
            out[0] = yl; out[1] = yr;
            for (int k = 2; k < 8; ++k) out[k] = 0.0;      // the host's other channels (7.1 tracks): silent
            inLvl = std::max (inLvl * 0.9997, std::abs (inL) + std::abs (inR));
            outLvl = std::max (outLvl * 0.9997, std::abs (yl) + std::abs (yr));
        }

        // Summoner Link (Puppeteer can listen to these): 0 = the tracked pitch (50 Hz .. 1 kHz, 0 when unvoiced), 1 = the transient
        static const char* linkSignalName (int k) { return k == 0 ? "Voice Pitch" : (k == 1 ? "Transient" : nullptr); }
        float linkSignal (int k) const
        {
            if (k == 0)
            {
                const double hz = inChord ? 0.0 : eng.voiceHz();
                return hz > 50.0 ? (float) std::min (1.0, std::log2 (hz / 50.0) / std::log2 (20.0)) : 0.0f;
            }
            return (float) std::min (1.0, std::max (0.0, (double) eng.transientAmount()));
        }

        void fillView (View& v) const
        {
            v.in = (float) std::min (1.0, inLvl * 1.5);
            v.out = (float) std::min (1.0, outLvl * 1.5);
            v.ratio = inChord ? std::pow (2.0f, (prm[pPitch] + prm[pFine] * 0.01f) / 12.0f) : eng.ratio();
            v.transient = inChord ? 0.0f : eng.transientAmount();
            v.latencyMs10 = (int) std::lround (1.0e4 * getLatencySamples() / sr);
            v.quality = (int) std::lround (prm[pQuality]);
            v.mode = (int) std::lround (prm[pMode]);
            v.voiceHz = inChord ? 0.0f : eng.voiceHz();
        }

        // the last seconds of the input, for Listen (AetherListen.h; the window reads it, never the audio thread)
        const aether::Ear& hearing() const { return *ear; }

    private:
        void apply()
        {
            aether::Params p;
            p.semitones = prm[pPitch]; p.cents = prm[pFine]; p.formant = prm[pFormant];
            p.formantLock = prm[pLock] > 0.5f; p.tonalityHz = prm[pTonal];
            p.transient = prm[pTrans] * 0.01f; p.attack = prm[pTrans] * 0.01f; p.link = prm[pLink] > 0.5f;
            p.mix = prm[pMix] * 0.01f; p.quality = (int) std::lround (prm[pQuality]);
            p.weight = prm[pWeight] * 0.01f; p.punch = prm[pPunch] * 0.01f;      // (1.1.0 never passed these on)
            const int md = (int) std::lround (prm[pMode]);
            p.mode = std::min (md, 2); p.body = prm[pBody] * 0.01f;
            p.formantTrack = prm[pFTrack] > 0.5f || (prm[pSound] > 0.5f && p.formantLock);      // (1.24.0: without it Keep Formants made a high voice far too quiet)
            p.lowDetail = prm[pLowDetail] > 0.5f;
            const bool fresh = prm[pSound] > 0.5f;
            p.natural = fresh;
            aether::ChordParams c;
            c.keep = fresh && p.formantLock; c.formant = fresh ? p.formant : 0.0f;
            const int notes[3] = { pNote1, pNote2, pNote3 }, moves[3] = { pMove1, pMove2, pMove3 };
            for (int j = 0; j < 3; ++j) { c.from[j] = (float) noteMidi (prm[(size_t) notes[j]]); c.move[j] = prm[(size_t) moves[j]]; }
            c.shift = p.semitones + p.cents * 0.01f; c.mix = p.mix;
            chord.set (c);
            if ((md == 3) != inChord) { inChord = md == 3; if (inChord) chord.reset(); else eng.reset(); }     // the one that was idle starts clean
            eng.set (p);
            outGainT = sk::dbToLin (prm[pOutput]);
        }

        double sr = 48000.0, inLvl = 0.0, outLvl = 0.0, outGain = 1.0, outGainT = 1.0;
        std::array<float, kNumParams> prm {};
        aether::Engine eng;
        aether::Chord chord;       // Mode = Chord
        std::shared_ptr<aether::Ear> ear = std::make_shared<aether::Ear>();      // (shared with the spare copy that Lock Randomness restarts from: what was heard stays)
        bool inChord = false;
    };
}
