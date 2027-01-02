#pragma once

// Crone's engine as the Summoner Kit wants it (docs/KIT.md): parameters in, MIDI in, stereo out. Plain C++.

#include "CroneDsp.h"
#include "CroneParams.h"
#include "CroneSpring.h"
#include "CroneThicket.h"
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
            // Thicket: the sequence as it plays (Corrupt may have moved it from the dials), and where each sequencer is
            float step[2][thk::kSteps] {};
            int bits[2] { 0, 0 }, at[2] { -1, -1 };
        };
        enum Command { cmdRestore = 0, cmdShiftA, cmdShiftB };
        enum Event { evStepValue = 1, evStepOn };   // from the window: sequencer, step, value (0..1) or on
        void event (int type, float s, float i, float v)
        {
            if (type == evStepValue) thorn.setStep ((int) s, (int) i, v);
            else if (type == evStepOn) thorn.setBit ((int) s, (int) i, v > 0.5f);
        }

        Dsp() { steps.tuned = true; steps.note.store (36); }
        Dsp (const Dsp&) = delete;
        // Lock Randomness restarts the engine with `dsp = pristine`: silence; the pattern and the settings stay
        Dsp& operator= (const Dsp& o) { if (this != &o) { seed = o.seed; reset(); } return *this; }

        void prepare (double sampleRate) { sr = sampleRate; player.prepare (sr); spring.prepare (sr); reset(); }
        const thk::Voice& thicket() const { return thorn; }
        void reset()
        {
            synth.prepare (sr, seed);
            thorn.prepare (sr, seed);
            keysHeld.fill (false); nKeys = 0;
            pedal = false; sustained.fill (false);
            player.reset(); spring.reset(); wet = -1.0;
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
            p.velFilter = part (pVelFilter); p.velVolume = part (pVelVolume);
            p.lfoBeats = kLfoBeats[std::min (9, std::max (0, choice (pLfoSync)))];
            springMix = part (pSpring);
            if (const float length = part (pSpringLength); length != springLength) { springLength = length; spring.setLength (length); }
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

            auto& t = thorn.p;
            t.pitch = v[tPitch]; t.modPitch = v[tModPitch]; t.wave = choice (tWave); t.modWave = choice (tModWave);
            t.osc = part (tOsc); t.mod = part (tMod); t.ring = part (tRing); t.noise = part (tNoise); t.fm = part (tFm);
            t.fold = part (tFold); t.bias = part (tBias); t.cutoff = v[tCutoff]; t.resonance = part (tResonance);
            t.band = part (tBand); t.order = choice (tOrder); t.blend = part (tBlend);
            t.decayA = v[tDecayA] * 0.001f; t.decayB = v[tDecayB] * 0.001f;
            t.envFm = part (tEnvFm); t.envPitch = part (tEnvPitch); t.envCutoff = part (tEnvCutoff); t.envFold = part (tEnvFold);
            t.rangeA = v[tRangeA]; t.rangeB = v[tRangeB]; t.lengthA = choice (tLengthA); t.lengthB = choice (tLengthB);
            t.corrupt = part (tCorrupt); t.scale = choice (tScale);
            t.stepsPerBeat = kStepsPerBeat[std::min (5, std::max (0, choice (tRate)))];
            t.tempo = p.tempo; t.volume = part (tVolume);
            static_assert (thk::numIns == tCableLast - tCable + 1, "a parameter for every Thicket input jack");
            for (int i = 0; i < thk::numIns; ++i) t.patch[(size_t) i] = (int) (v[tCable + i] + 0.5f) - 1;
            for (int s = 0; s < 2; ++s)
            {
                float steps8[thk::kSteps];
                for (int i = 0; i < thk::kSteps; ++i) steps8[i] = (float) std::lround (v[(s == 0 ? tStepA : tStepB) + i]) * 0.01f;
                thorn.take (s, steps8, choice (s == 0 ? tBitsA : tBitsB));
            }
            run = v[tRun] > 0.5f;
            if (const int m = choice (pMachine); m != machine)
            {
                if (machine >= 0) { synth.reset(); thorn.reset(); player.reset(); keysHeld.fill (false); nKeys = 0; sustained.fill (false); }
                machine = m;
            }
        }

        void setTransport (double bpm, double ppq, bool playing)
        {
            hostTempo = bpm;
            if (machine == 1)
            {
                thorn.p.tempo = followHost && bpm > 0.0 ? (float) bpm : ownTempo;
                const bool song = followHost && playing && bpm > 0.0;
                thorn.transport (song || run || nKeys > 0, song, ppq);
                return;
            }
            synth.p.tempo = followHost && bpm > 0.0 ? (float) bpm : ownTempo;
            if (followHost && playing && bpm > 0.0) { synth.syncArp (ppq); synth.syncLfo (ppq); }
            else synth.freeArp();
            player.begin (steps, followHost && bpm > 0.0 ? bpm : (double) ownTempo, ppq, playing);
        }

        // the step sequencer's pattern (SkSteps.h): the window writes it, it is saved with the session
        sk::steps::Pattern& pattern() const { return steps; }
        std::string saveExtra() const { return steps.save() + ";thicket1;" + thorn.save(); }
        bool loadExtra (const std::string& s)
        {
            const auto at = s.find (";thicket1;");
            steps.load (at == std::string::npos ? s : s.substr (0, at));
            if (at != std::string::npos) thorn.load (s.substr (at + 10));
            return true;
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            const auto n = (size_t) (d1 & 127);
            if (machine == 1)
            {
                // a key moves the sequence from middle C (the move stays after it), strikes both envelopes and runs while held
                if (type == 1 && d2 > 0)
                {
                    thorn.setTranspose (d1 - 60); thorn.strike (0.3 + 0.7 * d2 / 127.0);
                    if (! keysHeld[n]) { keysHeld[n] = true; ++nKeys; }
                }
                else if ((type == 1 || type == 2) && keysHeld[n]) { keysHeld[n] = false; --nKeys; }
                else if (type == 3) { keysHeld.fill (false); nKeys = 0; }
                return;
            }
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

        void command (int c)
        {
            if (c == cmdRestore) thorn.restore();
            else if (c == cmdShiftA) thorn.rotate (0);
            else if (c == cmdShiftB) thorn.rotate (1);
        }

        void fillView (View& v) const
        {
            v.env = (float) synth.envelopeLevel();
            v.arpNote = synth.arpSounding();
            v.arpLetter = synth.arpLetter();
            if (machine == 1) v.env = (float) thorn.envelope();
            for (int s = 0; s < 2; ++s)
            {
                for (int i = 0; i < thk::kSteps; ++i) v.step[s][i] = thorn.seq[(size_t) s].value[(size_t) i].load();
                v.bits[s] = thorn.seq[(size_t) s].bits.load();
                v.at[s] = thorn.pos[(size_t) s];
            }
        }

        void process (double, double, double* out)
        {
            double x = 0.0;
            if (machine == 1) x = thorn.sample();
            else
            {
                player.tick (steps, [this] (const sk::steps::Hit& h) { synth.stepOn (h.note, h.velocity, h.slide); },
                                    [this] (int note) { synth.stepOff (note); });
                x = synth.sample();
            }
            const auto tank = spring.process (x);
            wet = wet < 0.0 ? springMix : wet + (springMix - wet) * 0.002;
            for (int c = 0; c < 8; ++c) out[c] = c < 2 ? std::max (-1.0, std::min (1.0, x + tank[(size_t) c] * wet)) : 0.0;
        }

    private:
        Synth synth;
        thk::Voice thorn;
        int machine = -1, nKeys = 0;
        bool run = false;
        std::array<bool, 128> keysHeld {};
        mutable sk::steps::Pattern steps;
        sk::steps::Player player;
        SpringTank spring;
        double wet = -1.0;
        float springMix = 0.0f, springLength = -1.0f;
        double sr = 48000.0, hostTempo = 0.0;
        unsigned seed = 1;
        float ownTempo = 120.0f;
        bool followHost = true, pedal = false;
        std::array<bool, 128> sustained {};
    };
}
