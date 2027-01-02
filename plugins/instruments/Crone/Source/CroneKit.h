#pragma once

// Crone's engine as the Summoner Kit wants it (docs/KIT.md): parameters in, MIDI in, stereo out. Plain C++.

#include "CroneDsp.h"
#include "CroneParams.h"
#include "SkSpatial.h"

namespace crone
{
    class Dsp
    {
    public:
        struct View
        {
            float env = 0.0f;
            int arpNote = -1, arpLetter = -1;
        };

        void prepare (double sampleRate) { sr = sampleRate; reset(); }
        void reset()
        {
            synth.prepare (sr, seed);
            pedal = false; sustained.fill (false);
        }
        void regenerate (unsigned s) { seed = s; reset(); }
        int getLatencySamples() const { return sr < 80000.0 ? 24 : 0; }   // the decimator and the band-limiting
        void setOutput (sk::OutMode, double) {}                            // a mono voice: front left and right

        void setParams (const float* v)
        {
            auto& p = synth.p;
            const auto choice = [v] (Param i) { return (int) (v[i] + 0.5f); };
            const auto part = [v] (Param i) { return v[i] * 0.01f; };
            p.wave1 = choice (pWave1); p.octave1 = choice (pOctave1) - 2;
            p.wave2 = choice (pWave2); p.octave2 = choice (pOctave2) - 2;
            p.detune2 = v[pDetune]; p.tune = v[pTune]; p.sync = v[pSync] > 0.5f; p.drift = part (pDrift);
            p.mix1 = part (pMix1); p.mix2 = part (pMix2); p.noise = part (pNoise);
            p.cutoff = v[pCutoff]; p.resonance = part (pResonance); p.drive = part (pDrive); p.envAmount = part (pEnvAmount);
            p.keyTrack = 0.5f * (float) choice (pKeyTrack);
            p.attack = v[pAttack] * 0.001f; p.decay = v[pDecay] * 0.001f; p.sustain = part (pSustain); p.release = v[pRelease] * 0.001f;
            p.vcaMode = choice (pVca); p.retrigger = v[pRetrigger] > 0.5f;
            p.lfoShape = choice (pLfoShape); p.lfoRate = v[pLfoRate];
            p.lfoPitch = part (pLfoPitch); p.lfoCutoff = part (pLfoCutoff); p.lfoWidth = part (pLfoWidth);
            p.glide = v[pGlide] * 0.001f; p.bendRange = v[pBend]; p.volume = part (pVolume);
            p.arp = v[pArp] > 0.5f; p.latch = v[pLatch] > 0.5f;
            p.arpMode = choice (pArpMode); p.arpOctaves = choice (pArpOctaves) + 1;
            p.arpRate = kStepsPerBeat[std::min (5, std::max (0, choice (pArpRate)))];
            p.arpGate = part (pArpGate);
            for (int i = 0; i < 16; ++i) p.word[(size_t) i] = (int) (v[pWord + i] + 0.5f);
            p.highPass = v[pHighPass]; p.attenuator = v[pAttenuator];
            static_assert (numIns == pCableLast - pCable + 1, "a parameter for every input jack");
            for (int i = 0; i < numIns; ++i) p.patch[(size_t) i] = (int) (v[pCable + i] + 0.5f) - 1;
            followHost = v[pHostTempo] > 0.5f; ownTempo = v[pTempo];
            p.tempo = followHost && hostTempo > 0.0 ? (float) hostTempo : ownTempo;
        }

        void setTransport (double bpm, double ppq, bool playing)
        {
            hostTempo = bpm;
            synth.p.tempo = followHost && bpm > 0.0 ? (float) bpm : ownTempo;
            if (followHost && playing && bpm > 0.0) synth.syncArp (ppq);
            else synth.freeArp();
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            const auto n = (size_t) (d1 & 127);
            if (type == 1 && d2 > 0) { sustained[n] = false; synth.noteOn (d1, d2); }
            else if (type == 1 || type == 2) { if (pedal) sustained[n] = true; else synth.noteOff (d1); }
            else if (type == 3) { pedal = false; sustained.fill (false); synth.allNotesOff(); }
            else if (type == 4 && d1 == 1) synth.setWheel (d2 / 127.0);
            else if (type == 4 && d1 == 64)
            {
                pedal = d2 >= 64;
                if (! pedal)
                    for (int i = 0; i < 128; ++i)
                        if (sustained[(size_t) i]) { sustained[(size_t) i] = false; synth.noteOff (i); }
            }
            else if (type == 5) synth.setBend ((d1 - 8192) / 8192.0);
        }

        void command (int) {}

        void fillView (View& v) const
        {
            v.env = (float) synth.envelopeLevel();
            v.arpNote = synth.arpSounding();
            v.arpLetter = synth.arpLetter();
        }

        void process (double, double, double* out)
        {
            const double x = synth.sample();
            for (int c = 0; c < 8; ++c) out[c] = c < 2 ? x : 0.0;
        }

    private:
        Synth synth;
        double sr = 48000.0, hostTempo = 0.0;
        unsigned seed = 1;
        float ownTempo = 120.0f;
        bool followHost = true, pedal = false;
        std::array<bool, 128> sustained {};
    };
}
