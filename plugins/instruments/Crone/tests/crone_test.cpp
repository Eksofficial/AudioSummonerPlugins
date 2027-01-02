// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Crone/Source plugins/instruments/Crone/tests/crone_test.cpp -o /tmp/crone_test
// crone_test           checks tuning, aliasing, the filter, cables, extremes and CPU
// crone_test <folder>  also writes the demo sounds there as WAV files

#include "CroneKit.h"
#include <random>
#include <chrono>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

using namespace crone;
static int failures = 0;
static void check (bool ok, const char* what, double got)
{
    std::printf ("%s  %-46s %.4f\n", ok ? "ok  " : "FAIL", what, got);
    if (! ok) ++failures;
}

static std::vector<float> play (Synth& s, double rate, double seconds)
{
    std::vector<float> b ((size_t) (rate * seconds));
    s.render (b.data(), (int) b.size());
    return b;
}
static double rms (const std::vector<float>& b, size_t from = 0)
{
    double sum = 0.0; for (size_t i = from; i < b.size(); ++i) sum += (double) b[i] * b[i];
    return std::sqrt (sum / (double) (b.size() - from));
}
static double peak (const std::vector<float>& b)
{
    double m = 0.0; for (float v : b) m = std::max (m, (double) std::abs (v)); return m;
}
// frequency from the first to the last rising zero crossing after the start
static double pitchOf (const std::vector<float>& b, double rate)
{
    double first = -1.0, last = 0.0; int count = 0;
    for (size_t i = b.size() / 4; i < b.size(); ++i)
        if (b[i - 1] < 0.0f && b[i] >= 0.0f)
        {
            const double t = (double) (i - 1) + (double) b[i - 1] / (b[i - 1] - b[i]);
            if (first < 0.0) first = t; else ++count;
            last = t;
        }
    return count > 0 ? count * rate / (last - first) : 0.0;
}
static double cents (double got, double want) { return 1200.0 * std::log2 (got / want); }

static double toneAt (const std::vector<float>& b, double rate, double hz)
{
    const double pi = 3.14159265358979323846;
    double re = 0.0, im = 0.0, norm = 0.0;
    const size_t from = b.size() / 4, n = b.size() - from;
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * pi * (double) i / (double) n);
        re += w * b[from + i] * std::cos (2.0 * pi * hz * (double) i / rate);
        im += w * b[from + i] * std::sin (2.0 * pi * hz * (double) i / rate);
        norm += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / norm;
}

static Patch open()   // oscillator 1 alone, filter out of the way
{
    Patch p; p.cutoff = 20000.0f; p.resonance = 0.0f; p.drive = 0.0f; p.envAmount = 0.0f;
    p.keyTrack = 0.0f; p.drift = 0.0f; p.sustain = 1.0f; p.mix1 = 0.5f;
    return p;
}

static void writeWav (const std::string& path, const std::vector<float>& b, int rate)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) { ++failures; return; }
    const auto u32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    const auto u16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    const uint32_t bytes = (uint32_t) b.size() * 2;
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (1); u32 ((uint32_t) rate); u32 ((uint32_t) rate * 2); u16 (2); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    for (float v : b) u16 ((uint16_t) (int16_t) std::lrint (std::max (-1.0f, std::min (1.0f, v)) * 32767.0f));
    std::fclose (f);
}

// ---- demo sounds -----------------------------------------------------------
struct Step { int note; double beats, gate; };   // note < 0 is a rest; gate > 1 ties into the next

static std::vector<float> sequence (const Patch& patch, const std::vector<Step>& steps, double bpm,
                                    int rounds, std::function<void (Patch&, double)> move = {})
{
    Synth s; s.p = patch; s.prepare (48000.0, 7);
    std::vector<float> out;
    double total = 0.0; for (auto& st : steps) total += st.beats * rounds;
    const double beat = 60.0 / bpm;
    double done = 0.0;
    int tied = -1;
    const auto run = [&] (double seconds)
    {
        int n = (int) std::lrint (seconds * 48000.0);
        while (n > 0)
        {
            const int block = std::min (n, 64);
            if (move) move (s.p, (double) out.size() / (total * beat * 48000.0));
            const size_t at = out.size(); out.resize (at + (size_t) block);
            s.render (out.data() + at, block); n -= block;
        }
    };
    for (int r = 0; r < rounds; ++r)
        for (auto& st : steps)
        {
            const double len = st.beats * beat;
            if (st.note >= 0) s.noteOn (st.note, 100);
            if (tied >= 0 && tied != st.note) s.noteOff (tied);
            tied = -1;
            if (st.note >= 0 && st.gate > 1.0) { tied = st.note; run (len); }
            else if (st.note >= 0) { run (len * st.gate); s.noteOff (st.note); run (len * (1.0 - st.gate)); }
            else run (len);
            done += st.beats;
        }
    s.allNotesOff();
    run (1.5);
    return out;
}

static void demos (const std::string& dir)
{
    const auto save = [&] (const char* name, std::vector<float> b)
    {
        std::printf ("      %-24s %5.1f s  peak %.2f  rms %.1f dB\n", name, b.size() / 48000.0, peak (b), 20.0 * std::log10 (rms (b) + 1.0e-12));
        writeWav (dir + "/" + name + ".wav", b, 48000);
    };
    {   // two detuned saws, short filter envelope
        Patch p; p.octave1 = -1; p.octave2 = -1; p.detune2 = 0.08f; p.mix1 = 0.8f; p.mix2 = 0.8f;
        p.cutoff = 180.0f; p.resonance = 0.3f; p.drive = 0.55f; p.envAmount = 0.45f;
        p.attack = 0.002f; p.decay = 0.22f; p.sustain = 0.15f; p.release = 0.1f; p.retrigger = true; p.volume = 0.8f;
        save ("crone_1_bass", sequence (p, { {36,.5,.6},{36,.5,.5},{48,.5,.4},{36,.5,.6},{39,.5,.6},{36,.5,.5},{43,.5,.8},{41,.5,.5} }, 112, 4));
    }
    {   // one drone, cutoff swept by hand at high resonance
        Patch p; p.octave1 = -1; p.octave2 = -2; p.wave2 = square; p.mix1 = 0.7f; p.mix2 = 0.6f;
        p.resonance = 0.82f; p.drive = 0.4f; p.envAmount = 0.0f; p.vcaMode = vcaKeys;
        save ("crone_2_sweep", sequence (p, { {36,16,.98} }, 100, 1, [] (Patch& q, double t)
              { q.cutoff = (float) (80.0 * std::pow (2.0, 6.5 * std::sin (3.14159265 * std::min (1.0, t)))); }));
    }
    {   // hard sync, oscillator 2 bent by the envelope through a cable
        Patch p; p.sync = true; p.mix1 = 0.0f; p.mix2 = 0.9f; p.wave2 = saw; p.detune2 = 7.0f;
        p.cutoff = 5000.0f; p.resonance = 0.15f; p.envAmount = 0.1f; p.glide = 0.08f;
        p.decay = 0.9f; p.sustain = 0.25f; p.retrigger = true; p.attenuator = 2.0f;
        p.cable (oEnv, iAtten); p.cable (oAtten, iPitch2);
        p.lfoPitch = 0.08f; p.lfoRate = 5.5f;
        save ("crone_3_sync_lead", sequence (p, { {60,1,1.1},{63,1,1.1},{67,1,.9},{70,1,1.1},{72,2,.9},{67,2,.9} }, 100, 2));
    }
    {   // slow pulse-width pad
        Patch p; p.wave1 = square; p.wave2 = square; p.detune2 = 0.12f; p.mix1 = 0.6f; p.mix2 = 0.6f;
        p.lfoRate = 0.45f; p.lfoWidth = 0.75f; p.lfoShape = lfoSine; p.cutoff = 900.0f; p.resonance = 0.25f;
        p.envAmount = 0.2f; p.attack = 0.9f; p.decay = 2.0f; p.sustain = 0.7f; p.release = 1.4f; p.drift = 0.6f;
        save ("crone_4_pwm", sequence (p, { {48,4,.9},{44,4,.9},{46,4,.9},{43,4,.9} }, 100, 1));
    }
    {   // plucks: fast envelope, triangle plus a narrow pulse an octave up
        Patch p; p.wave1 = triangle; p.wave2 = pulse; p.octave2 = 1; p.mix1 = 0.9f; p.mix2 = 0.35f;
        p.cutoff = 250.0f; p.resonance = 0.55f; p.envAmount = 0.6f; p.keyTrack = 1.0f;
        p.attack = 0.001f; p.decay = 0.3f; p.sustain = 0.0f; p.release = 0.3f; p.retrigger = true; p.volume = 0.85f;
        save ("crone_5_pluck", sequence (p, { {60,.25,.6},{67,.25,.6},{72,.25,.6},{75,.25,.6},{74,.25,.6},{72,.25,.6},{67,.25,.6},{63,.25,.6} }, 100, 6));
    }
    {   // latched arpeggio: four chords, each played once and left to run
        Patch p; p.arp = true; p.latch = true; p.arpMode = arpUpDown; p.arpOctaves = 2; p.tempo = 118.0f;
        p.arpRate = 4.0f; p.arpGate = 0.55f; p.mix1 = 0.75f; p.mix2 = 0.6f; p.detune2 = 0.1f; p.wave2 = square;
        p.cutoff = 300.0f; p.resonance = 0.6f; p.drive = 0.4f; p.envAmount = 0.5f;
        p.attack = 0.002f; p.decay = 0.18f; p.sustain = 0.1f; p.release = 0.15f; p.volume = 0.8f;
        Synth s; s.p = p; s.prepare (48000.0, 7);
        const std::vector<std::vector<int>> chords { { 48,51,55 }, { 44,48,51 }, { 46,50,53 }, { 43,46,50 } };
        std::vector<float> out;
        const int bar = (int) std::lrint (4.0 * 60.0 / 118.0 * 48000.0);
        for (size_t c = 0; c < chords.size() * 2; ++c)
        {
            for (int n : chords[c % chords.size()]) s.noteOn (n, 100);
            for (int n : chords[c % chords.size()]) s.noteOff (n);
            const size_t at = out.size(); out.resize (at + (size_t) bar);
            s.p.cutoff = 300.0f + 150.0f * (float) c;
            s.render (out.data() + at, bar);
        }
        s.allNotesOff();
        const size_t at = out.size(); out.resize (at + 48000); s.render (out.data() + at, 48000);
        save ("crone_7_latch_arp", out);
    }
    {   // cables only: the filter sings and is the voice, oscillator 2 shakes it
        Patch p; p.mix1 = 0.0f; p.resonance = 1.0f; p.cutoff = 261.63f; p.keyTrack = 1.0f; p.envAmount = 0.0f;
        p.octave2 = -1; p.wave2 = triangle; p.glide = 0.15f; p.attack = 0.05f; p.decay = 1.0f; p.sustain = 0.8f; p.release = 0.8f;
        p.attenuator = 0.25f; p.cable (oOsc2, iAtten); p.cable (oAtten, iCutoff); p.volume = 0.85f;
        save ("crone_6_singing_filter", sequence (p, { {60,2,1.1},{67,2,1.1},{65,2,.9},{72,2,1.1},{70,4,.9} }, 100, 1,
              [] (Patch& q, double t) { q.attenuator = (float) (0.9 * t); }));
    }
}

int main (int argc, char** argv)
{
    const double rates[] = { 44100.0, 48000.0, 96000.0, 192000.0 };

    for (double rate : rates)       // every wave in tune, at two heights
    {
        double worst = 0.0;
        for (int wave = triangle; wave <= pulse; ++wave)
            for (int note : { 33, 93 })
            {
                Synth s; s.p = open(); s.p.wave1 = wave; s.prepare (rate); s.noteOn (note, 100);
                const double want = 440.0 * std::pow (2.0, (note - 69) / 12.0);
                worst = std::max (worst, std::abs (cents (pitchOf (play (s, rate, 1.0), rate), want)));
            }
        check (worst < 2.0, ("oscillator tuning, cents, " + std::to_string ((int) rate)).c_str(), worst);
    }

    {   // anything between the harmonics of a high saw is aliasing
        Synth s; s.p = open(); s.prepare (48000.0); s.noteOn (99, 100);   // 2489 Hz
        auto b = play (s, 48000.0, 1.0);
        const double f = 440.0 * std::pow (2.0, (99 - 69) / 12.0), base = toneAt (b, 48000.0, f);
        double worst = 0.0;
        for (double hz = 60.0; hz < 16000.0; hz += 37.0)
        {
            bool harmonic = false;
            for (int h = 1; h <= 10; ++h) if (std::abs (hz - h * f) < 25.0) harmonic = true;
            if (! harmonic) worst = std::max (worst, toneAt (b, 48000.0, hz));
        }
        const double db = 20.0 * std::log10 (worst / base);
        check (db < -45.0, "aliasing below 16 kHz, dB under the note", db);
    }

    {   // a singing filter tracks the keys
        double worst = 0.0;
        for (int note : { 36, 48, 60, 72, 84 })
        {
            Synth s; s.p = open(); s.p.mix1 = 0.0f; s.p.resonance = 1.0f; s.p.cutoff = 261.6256f; s.p.keyTrack = 1.0f;
            s.prepare (48000.0); s.noteOn (note, 100);
            play (s, 48000.0, 5.0);   // let the low notes settle
            auto b = play (s, 48000.0, 2.0);
            worst = std::max (worst, std::abs (cents (pitchOf (b, 48000.0), 440.0 * std::pow (2.0, (note - 69) / 12.0))));
            check (rms (b, b.size() / 2) > 0.05, "filter sings by itself, rms", rms (b, b.size() / 2));
        }
        check (worst < 25.0, "singing filter tuning, cents", worst);
    }

    {   // slope: about 24 dB per octave well above the cutoff
        const auto level = [] (int note)
        {
            Synth s; s.p = open(); s.p.wave1 = triangle; s.p.mix1 = 0.2f; s.p.cutoff = 200.0f;
            s.prepare (48000.0); s.noteOn (note, 100);
            return toneAt (play (s, 48000.0, 1.0), 48000.0, 440.0 * std::pow (2.0, (note - 69) / 12.0));
        };
        const double slope = 20.0 * std::log10 (level (93) / level (105));   // 1760 -> 3520 Hz
        check (slope > 22.0 && slope < 28.0, "filter slope, dB per octave", slope);
    }

    {   // cables change the sound; a second run with the same seed is the same
        const auto run = [] (bool cabled, uint32_t seed)
        {
            Synth s; s.p.noise = 0.2f; s.p.drift = 1.0f;
            if (cabled) { s.p.cable (oNoise, iHighPass); s.p.cable (oHighPass, iFilter); }
            s.prepare (48000.0, seed); s.noteOn (48, 100);
            return play (s, 48000.0, 0.5);
        };
        check (run (false, 3) == run (false, 3), "same seed repeats", 1.0);
        check (run (false, 3) != run (false, 4), "another seed differs", 1.0);
        check (run (false, 3) != run (true, 3), "cables change the sound", 1.0);
        Synth s; s.p = open(); s.p.cable (oGate, iAmp); s.p.vcaMode = vcaDrone; s.prepare (48000.0);
        check (peak (play (s, 48000.0, 0.2)) < 1.0e-6, "gate cable keeps a drone shut", 0.0);
    }

    {   // the arpeggiator: 120 beats a minute in sixteenths is a step every 0.125 s
        const auto heard = [] (Synth& s, int steps)
        {
            std::vector<int> notes; std::vector<float> b (6000);
            for (int i = 0; i < steps; ++i)
            {
                s.render (b.data(), 100); notes.push_back (s.arpSounding());
                s.render (b.data(), 5900);
            }
            return notes;
        };
        const auto make = [] (int mode, bool latch)
        {
            Synth s; s.p.arp = true; s.p.latch = latch; s.p.arpMode = mode; s.prepare (48000.0);
            s.noteOn (64, 100); s.noteOn (60, 100); s.noteOn (67, 100);
            return s;
        };
        const auto is = [&] (Synth& s, std::vector<int> want, const char* what)
        { check (heard (s, (int) want.size()) == want, what, (double) want.size()); };

        { auto s = make (arpUp, false);     is (s, { 60,64,67,60,64,67 }, "arp up"); }
        { auto s = make (arpDown, false);   is (s, { 67,64,60,67 }, "arp down"); }
        { auto s = make (arpUpDown, false); is (s, { 60,64,67,64,60,64 }, "arp up and down"); }
        { auto s = make (arpPlayed, false); is (s, { 64,60,67,64 }, "arp in the order played"); }
        { auto s = make (arpUp, false); s.p.arpOctaves = 2; is (s, { 60,64,67,72,76,79,60 }, "arp over two octaves"); }
        {
            auto s = make (arpUp, true);
            s.noteOff (60); s.noteOff (64); s.noteOff (67);
            is (s, { 60,64,67,60 }, "latch keeps the chord after the keys");
            s.noteOn (65, 100); s.noteOn (69, 100); s.noteOff (65); s.noteOff (69);
            const auto next = heard (s, 4);
            check (std::all_of (next.begin(), next.end(), [] (int n) { return n == 65 || n == 69; }), "the next chord replaces the latched one", 4.0);
            s.p.latch = false;
            std::vector<float> b (96000); s.render (b.data(), 96000); s.render (b.data(), 9600);
            b.resize (9600);
            check (s.arpSounding() < 0 && peak (b) < 1.0e-3, "latch off with no keys goes quiet", peak (b));
        }
        {
            auto s = make (arpUp, false);
            s.noteOff (60); s.noteOff (64); s.noteOff (67);
            check (heard (s, 2) == std::vector<int> { -1, -1 }, "no latch: stops with the keys", 0.0);
        }
        {
            auto s = make (arpUp, false);
            heard (s, 2); s.p.arp = false;
            std::vector<float> b (24000); s.render (b.data(), 24000);
            check (s.arpSounding() < 0 && rms (b, 12000) > 0.01, "arp off: held keys play on", rms (b, 12000));
        }
        {
            auto a = make (arpRandom, true), b = make (arpRandom, true);
            check (heard (a, 16) == heard (b, 16), "random order repeats with its seed", 16.0);
        }
    }

    {   // a word: with C held, every letter is its own note; H is the next A; a space rests
        const auto heard = [] (int root, std::initializer_list<int> letters, int mode, int steps)
        {
            Synth s; s.p.arp = true; s.p.arpMode = mode;
            size_t i = 0; for (int l : letters) s.p.word[i++] = l;
            s.prepare (48000.0); s.noteOn (root, 100);
            std::vector<int> notes; std::vector<float> b (6000);
            for (int n = 0; n < steps; ++n)
            {
                s.render (b.data(), 100); notes.push_back (s.arpSounding());
                s.render (b.data(), 5900);
            }
            return notes;
        };
        // C A B, a rest, H: 48, 45, 47, -1, 57
        check (heard (48, { 3,1,2,27,8 }, arpUp, 6) == std::vector<int> { 48,45,47,-1,57,48 }, "a word is spelled", 6.0);
        check (heard (50, { 3,1,2 }, arpUp, 3) == std::vector<int> { 50,47,49 }, "another key moves the word", 3.0);
        check (heard (48, { 3,1,2 }, arpDown, 3) == std::vector<int> { 47,45,48 }, "and it runs backwards", 3.0);
    }

    {   // pulling a gate cable hands the envelope back to the keys, and parameters carry the cables
        Synth s; s.p.cable (oLfo, iGate); s.p.lfoRate = 0.2f; s.prepare (48000.0);
        play (s, 48000.0, 0.5);
        s.p.patch[iGate] = -1; play (s, 48000.0, 2.0);
        check (s.envelopeLevel() < 0.001, "a pulled gate cable leaves nothing stuck", s.envelopeLevel());

        const auto sound = [] (std::vector<float> v)
        {
            Dsp d; d.prepare (48000.0); d.setParams (v.data()); d.midiEvent (1, 1, 48, 100);
            std::vector<float> b; double out[8];
            for (int i = 0; i < 24000; ++i) { d.process (0, 0, out); b.push_back ((float) out[0]); }
            return b;
        };
        auto v = sk::presetValues (presets()[0], kParams, kNumParams);
        const auto plain = sound (v);
        v[pCable + iFilter] = (float) (oNoise + 1);
        check (sound (v) != plain, "a cable parameter reaches the engine", 1.0);
    }

    {   // the spring rings on after the note and dies; off, it adds nothing
        const auto tail = [] (float mix, double from, double to)
        {
            auto v = sk::presetValues (presets()[0], kParams, kNumParams);
            v[pSpring] = mix; v[pRelease] = 5.0f;
            Dsp d; d.prepare (48000.0); d.setParams (v.data());
            double out[8]; std::vector<float> b;
            d.midiEvent (1, 1, 60, 100);
            for (int i = 0; i < 12000; ++i) d.process (0, 0, out);
            d.midiEvent (2, 1, 60, 0);
            for (int i = 0; i < (int) (to * 48000.0); ++i) { d.process (0, 0, out); if (i >= (int) (from * 48000.0)) b.push_back ((float) (out[0] + out[1])); }
            return peak (b);
        };
        check (tail (0.0f, 0.3, 0.6) < 1.0e-3, "no spring, no tail", tail (0.0f, 0.3, 0.6));
        check (tail (60.0f, 0.3, 0.6) > 0.005, "the spring rings on", tail (60.0f, 0.3, 0.6));
        check (tail (60.0f, 6.0, 6.5) < 1.0e-3, "and dies away", tail (60.0f, 6.0, 6.5));
    }

    {   // LFO sync, velocity, and the step sequencer
        const auto locked = [] (double songBeat)
        {
            Synth s; s.p.lfoBeats = 1.0; s.p.tempo = 120.0f; s.p.lfoPitch = 0.5f; s.p.drift = 0.0f;
            s.prepare (48000.0, 1); s.syncLfo (songBeat); s.noteOn (60, 100);
            return play (s, 48000.0, 0.2);
        };
        const auto gap = [] (const std::vector<float>& a, const std::vector<float>& b) { double d = 0.0; for (size_t i = 0; i < a.size(); ++i) d = std::max (d, (double) std::abs (a[i] - b[i])); return d; };
        check (gap (locked (3.25), locked (7.25)) < 1.0e-6, "synced LFO: the same place in the beat sounds the same", gap (locked (3.25), locked (7.25)));
        check (gap (locked (3.25), locked (3.75)) > 0.05, "synced LFO: another place does not", gap (locked (3.25), locked (3.75)));

        const auto level = [] (int vel, float filterAmount, float volumeAmount)
        {
            Synth q; q.p.velFilter = filterAmount; q.p.velVolume = volumeAmount; q.p.envAmount = 0.0f; q.p.cutoff = 3000.0f;
            q.prepare (48000.0); q.noteOn (60, vel); play (q, 48000.0, 0.1);
            return rms (play (q, 48000.0, 0.3));
        };
        check (std::abs (level (30, 0.0f, 0.0f) - level (127, 0.0f, 0.0f)) < 1.0e-6, "velocity dials at zero change nothing", 0.0);
        check (level (30, 0.0f, 1.0f) < 0.5 * level (127, 0.0f, 1.0f), "velocity to volume", level (30, 0.0f, 1.0f) / level (127, 0.0f, 1.0f));
        check (level (30, 1.0f, 0.0f) < 0.9 * level (127, 1.0f, 0.0f), "velocity to filter", level (30, 1.0f, 0.0f) / level (127, 1.0f, 0.0f));

        auto v = sk::presetValues (presets()[0], kParams, kNumParams);
        Dsp d; d.prepare (48000.0); d.setParams (v.data());
        d.pattern().length.store (4); d.pattern().rate.store (3);
        for (int i : { 0, 2 }) { d.pattern().on[i].store (1); d.pattern().row[i].store ((std::uint8_t) (i == 0 ? 0 : 7)); }
        double out[8]; std::vector<float> b;
        d.pattern().play.store (true);
        for (int i = 0; i < 48000; ++i) { if (i % 128 == 0) d.setTransport (120.0, 0.0, false); d.process (0, 0, out); b.push_back ((float) out[0]); }
        check (rms (b) > 0.01, "the step strip plays by itself", rms (b));
        Dsp e; e.prepare (48000.0); e.loadExtra (d.saveExtra());
        check (e.saveExtra() == d.saveExtra() && ! e.pattern().empty(), "the pattern is saved and loaded", 1.0);
        d.pattern().play.store (false);
        for (int i = 0; i < 96000; ++i) { if (i % 128 == 0) d.setTransport (120.0, 0.0, false); d.process (0, 0, out); }
        d.process (0, 0, out);
        check (std::abs (out[0]) < 1.0e-3, "and stops clean", std::abs (out[0]));

        int tuned = 0;
        for (int i = 0; i < (int) presets().size(); ++i) { sk::steps::Pattern p; p.tuned = true; presetPattern (i, p); if (! p.empty()) ++tuned; }
        check (tuned == 3, "three presets bring a tune", tuned);
    }

    {   // Thicket: the second machine
        const auto base = [] (const char* name = "Thicket Init")
        {
            for (const auto& preset : presets()) if (std::string (preset.name) == name) return sk::presetValues (preset, kParams, kNumParams);
            return std::vector<float> (kNumParams, 0.0f);
        };
        const auto render = [] (Dsp& d, int n, double bpm = 120.0, bool playing = false)
        {
            std::vector<float> b; double out[8];
            for (int i = 0; i < n; ++i)
            {
                if (i % 128 == 0) d.setTransport (bpm, i * bpm / 60.0 / 48000.0, playing);
                d.process (0, 0, out); b.push_back ((float) out[0]);
            }
            return b;
        };
        const auto differ = [] (const std::vector<float>& a, const std::vector<float>& b) { double m = 0.0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, (double) std::abs (a[i] - b[i])); return m; };

        auto v = base();
        check (presetSide (0) == 0 && paramSide (pCutoff) == 0 && paramSide (tCutoff) == 1 && paramSide (pSpring) == -1, "each machine owns its controls", 1.0);
        check (v[pMachine] > 0.5f && v[tRun] < 0.5f, "a Thicket preset turns Thicket on and does not press Run", v[pMachine]);
        { Dsp d; d.prepare (48000.0); d.setParams (v.data()); check (peak (render (d, 24000)) < 1.0e-6, "silent until run, played or the song plays", 0.0); }
        v[tRun] = 1.0f;
        std::vector<float> first;
        { Dsp d; d.prepare (48000.0); d.setParams (v.data()); first = render (d, 96000); check (rms (first) > 0.01, "Run plays by itself", rms (first)); }
        { Dsp d; d.prepare (48000.0); d.setParams (v.data()); check (differ (first, render (d, 96000)) < 1.0e-6, "the same seed repeats", 0.0); }
        { auto w = base(); Dsp d; d.prepare (48000.0); d.setParams (w.data()); check (rms (render (d, 48000, 120.0, true)) > 0.01, "it runs while the project plays", 1.0); }

        {   // Corrupt rewrites the sequence, the project keeps it, restore brings the dials back
            auto w = v; w[tCorrupt] = 80.0f;
            Dsp d; d.prepare (48000.0); d.setParams (w.data()); render (d, 192000);
            Dsp::View view; d.fillView (view);
            int moved = 0; for (int i = 0; i < 8; ++i) if (std::abs (view.step[0][i] - w[tStepA + i] * 0.01f) > 0.001f) ++moved;
            check (moved >= 4, "Corrupt rewrites steps", moved);
            d.setParams (w.data()); Dsp::View same; d.fillView (same);
            check (same.step[0][3] == view.step[0][3] && same.bits[0] == view.bits[0], "and the dials do not undo it by themselves", 1.0);
            const std::string saved = d.saveExtra();
            Dsp e; e.prepare (48000.0); e.loadExtra (saved); e.setParams (w.data());
            Dsp::View back; e.fillView (back);
            bool equal = back.bits[0] == view.bits[0] && back.bits[1] == view.bits[1];
            for (int s = 0; s < 2; ++s) for (int i = 0; i < 8; ++i) equal = equal && std::abs (back.step[s][i] - view.step[s][i]) < 1.0e-3f;
            check (equal, "a project brings the corrupted sequence back", equal);
            d.command (Dsp::cmdRestore); d.fillView (back);
            check (std::abs (back.step[0][3] - w[tStepA + 3] * 0.01f) < 1.0e-6 && back.bits[0] == (int) w[tBitsA], "restore", back.step[0][3]);
            d.command (Dsp::cmdShiftA); d.fillView (view);
            check (std::abs (view.step[0][1] - back.step[0][0]) < 1.0e-6 && std::abs (view.step[0][0] - back.step[0][7]) < 1.0e-6, "shift moves every step on", view.step[0][1]);
        }
        {   // unequal lengths, steps off, scale
            auto w = v; w[tLengthA] = 8; w[tLengthB] = 3;
            Dsp d; d.prepare (48000.0); d.setParams (w.data()); render (d, 6000 * 11 + 100);
            Dsp::View view; d.fillView (view);
            check (view.at[0] == 3 && view.at[1] == 2, "the sequencers keep their own lengths", view.at[0] * 10 + view.at[1]);
            w[tBitsA] = 0; w[tBitsB] = 0;
            Dsp e; e.prepare (48000.0); e.setParams (w.data());
            check (peak (render (e, 48000)) < 1.0e-6, "steps off are rests", 0.0);
            check (thk::quantise (1.0, 2) == 0.0 && thk::quantise (6.0, 3) == 5.0 && thk::quantise (3.4, 0) == 3.4, "the scale", thk::quantise (6.0, 3));
        }
        {   // every jack does something, and nothing blows up
            std::mt19937 r (7);
            double worst = 0.0; bool finite = true;
            for (int n = 0; n < 200; ++n)
            {
                auto w = v;
                for (int i = pMachine + 1; i < kNumParams; ++i)
                {
                    const auto& info = kParams[i];
                    const float x = (float) (r() % 1001) / 1000.0f;
                    w[(size_t) i] = info.lo + std::floor (x * (info.hi - info.lo) + 0.5f);
                }
                w[tRun] = 1.0f;
                Dsp d; d.prepare (48000.0); d.setParams (w.data());
                for (float s : render (d, 6000, 200.0)) { finite = finite && std::isfinite (s); worst = std::max (worst, (double) std::abs (s)); }
            }
            check (finite && worst <= 1.0, "200 random Thickets stay finite", worst);
            int deaf = 0;
            for (int i = 0; i < thk::numIns; ++i)
            {
                auto w = v; w[tEnvFm] = 40.0f; w[tNoise] = 30.0f; w[tBlend] = 50.0f;
                Dsp a; a.prepare (48000.0); a.setParams (w.data()); const auto plain = render (a, 48000);
                w[tCable + i] = (float) (thk::oSeqB + 1);
                if (i == thk::iTrigA || i == thk::iTrigB) w[tCable + i] = (float) (thk::oTrigB + 1);
                Dsp b; b.prepare (48000.0); b.setParams (w.data());
                if (differ (plain, render (b, 48000)) < 1.0e-3) { ++deaf; std::printf ("      silent jack %d\n", i); }
            }
            check (deaf == 0, "every Thicket input jack is heard", deaf);
        }
        for (double sr : { 48000.0, 96000.0 })
        {
            Dsp d; d.prepare (sr); d.setParams (v.data()); double out[8];
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < (int) (sr * 5.0); ++i) { if (i % 128 == 0) d.setTransport (120.0, 0.0, false); d.process (0, 0, out); }
            const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            check (took / 5.0 * 100.0 < 12.0, sr < 80000.0 ? "Thicket CPU, % of one core, 48000" : "Thicket CPU, % of one core, 96000", took / 5.0 * 100.0);
        }
    }

    {   // release ends in silence
        Synth s; s.prepare (48000.0); s.noteOn (60, 100); play (s, 48000.0, 0.3); s.noteOff (60);
        play (s, 48000.0, 1.5);
        auto tail = play (s, 48000.0, 0.2);
        check (peak (tail) < 1.0e-4, "silent after release, peak", peak (tail));
    }

    {   // random patches, cables and keys: finite and never over full scale
        std::srand (11);
        const auto r = [] { return (float) std::rand() / (float) RAND_MAX; };
        double worst = 0.0; bool finite = true;
        for (int trial = 0; trial < 300; ++trial)
        {
            Synth s; auto& p = s.p;
            p.wave1 = std::rand() % 4; p.wave2 = std::rand() % 4; p.octave1 = std::rand() % 5 - 2; p.octave2 = std::rand() % 5 - 2;
            p.detune2 = r() * 14.0f - 7.0f; p.sync = r() > 0.5f; p.drift = r(); p.mix1 = r(); p.mix2 = r(); p.noise = r();
            p.cutoff = 20.0f + r() * 19980.0f; p.resonance = r() > 0.5f ? 1.0f : r(); p.drive = r(); p.envAmount = r() * 2.0f - 1.0f;
            p.lfoRate = r() * 500.0f; p.lfoShape = std::rand() % 4; p.lfoPitch = r(); p.lfoCutoff = r(); p.lfoWidth = r();
            p.attack = r() * 0.1f; p.attenuator = r() * 10.0f - 5.0f; p.volume = 1.0f; p.glide = r() * 0.2f; p.vcaMode = std::rand() % 3;
            for (int i = 0; i < numIns; ++i) if (r() > 0.7f) p.patch[(size_t) i] = std::rand() % numOuts;
            s.prepare (rates[trial % 4], (uint32_t) trial);
            for (int n = 0; n < 6; ++n)
            {
                if (r() > 0.3f) s.noteOn (std::rand() % 128, 1 + std::rand() % 127); else s.noteOff (std::rand() % 128);
                s.setBend (r() * 2.0f - 1.0f); s.setWheel (r());
                for (float v : play (s, rates[trial % 4], 0.03)) { if (! std::isfinite (v)) finite = false; worst = std::max (worst, (double) std::abs (v)); }
            }
        }
        check (finite, "random patches stay finite", 300.0);
        check (worst <= 1.0, "random patches, peak", worst);
    }

    {   // the plugin's side: every preset makes a sound at a sane level, MIDI and the host clock work
        const auto& list = presets();
        double loudest = -200.0, quietest = 100.0, worstPeak = 0.0;
        for (const auto& preset : list)
        {
            const auto v = sk::presetValues (preset, kParams, kNumParams);
            Dsp d; d.prepare (48000.0); d.setParams (v.data());
            std::vector<float> b; double out[8];
            const int index = (int) (&preset - list.data());
            sk::steps::Pattern tune; tune.tuned = true; presetPattern (index, tune);
            if (! tune.empty()) { d.pattern().load (tune.save()); d.pattern().play.store (true); }
            else d.midiEvent (1, 1, presetSide (index) == 1 ? 60 : 48, 100);
            for (int i = 0; i < 192000; ++i)
            {
                if (i % 256 == 0) d.setTransport (120.0, 0.0, false);
                d.process (0, 0, out); b.push_back ((float) out[0]);
            }
            double most = 0.0;   // the loudest 0.4 s: a short pluck is judged by how loud it is, not by its silence
            for (size_t from = 0; from + 19200 <= b.size(); from += 4800)
                most = std::max (most, rms (std::vector<float> (b.begin() + (long) from, b.begin() + (long) from + 19200)));
            const double db = 20.0 * std::log10 (most + 1.0e-12);
            std::printf ("      preset %-18s loud %6.1f dB  peak %.2f\n", preset.name, db, peak (b));
            loudest = std::max (loudest, db); quietest = std::min (quietest, db); worstPeak = std::max (worstPeak, peak (b));
        }
        check (quietest > -26.0, "quietest preset, loudest 0.4 s, dB", quietest);
        check (loudest < -10.0, "loudest preset, dB", loudest);
        check (worstPeak < 0.99, "preset peaks", worstPeak);

        auto v = sk::presetValues (list[0], kParams, kNumParams);
        v[pArp] = 1.0f;
        Dsp d; d.prepare (48000.0); d.setParams (v.data());
        double out[8]; Dsp::View view;
        const auto run = [&] (int n) { for (int i = 0; i < n; ++i) d.process (0, 0, out); d.fillView (view); };
        d.midiEvent (1, 1, 60, 100); d.midiEvent (1, 1, 64, 100);
        // 90 beats a minute, sixteenths, starting on beat 8: a step every 8000 samples
        d.setTransport (90.0, 8.0, true); run (100);
        const int first = view.arpNote; run (8000); const int second = view.arpNote;
        check (first == 60 && second == 64, "arp follows the host clock", second);
        d.setTransport (90.0, 8.5 + 0.9 / 4.0, true); run (10);
        check (view.arpNote < 0, "the gate closes at the host's position", view.arpNote);
        d.midiEvent (3, 1, 0, 0); v[pArp] = 0.0f; d.setParams (v.data()); d.setTransport (90.0, 0.0, false);
        d.midiEvent (4, 1, 64, 127); d.midiEvent (1, 1, 60, 100); d.midiEvent (2, 1, 60, 0); run (24000);
        check (view.env > 0.3f, "the sustain pedal holds a note", view.env);
        d.midiEvent (4, 1, 64, 0); run (48000);
        check (view.env < 0.01f, "and lets it go", view.env);
    }

    for (double rate : { 48000.0, 96000.0 })
    {
        Synth s; s.p.mix2 = 0.8f; s.p.resonance = 0.7f; s.p.lfoCutoff = 0.4f; s.prepare (rate); s.noteOn (48, 100);
        const auto t0 = std::chrono::steady_clock::now();
        play (s, rate, 10.0);
        const double load = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 10.0;
        check (load < 20.0, ("CPU, % of one core, " + std::to_string ((int) rate)).c_str(), load);
    }

    if (argc > 1) demos (argv[1]);
    std::printf ("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
