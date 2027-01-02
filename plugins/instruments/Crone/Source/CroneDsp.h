#pragma once

// Crone: a monophonic semi-modular synth voice (plain C++, no JUCE). docs/CRONE.md.
//
//   osc 1 + osc 2 + noise -> mixer -> 24 dB transistor ladder -> amp
//   one ADSR, one LFO, a separate one-pole high-pass that is only heard when patched.
//
// Every connection above is "normalled": a cable into an input (patch[input] = output)
// replaces it. Patched signals are read as they were last computed, so a loop through
// the jacks costs one internal sample of delay.
//
// The voice runs at twice the host rate below 80 kHz and is decimated back.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace crone
{
    enum Wave { triangle, saw, square, pulse };
    enum LfoShape { lfoSine, lfoSaw, lfoRamp, lfoSquare };
    enum VcaMode { vcaEnv, vcaKeys, vcaDrone };
    enum ArpMode { arpUp, arpDown, arpUpDown, arpPlayed, arpRandom };

    // Output jacks. Audio is about -1..1; pitch CV is in octaves from middle C.
    enum Out { oOsc1, oOsc2, oNoise, oMix, oFilter, oHighPass, oEnv, oLfo,
               oKey, oGate, oVelocity, oWheel, oAtten, numOuts };

    // Input jacks.
    enum In { iPitch1,      // +1 = one octave up
              iPitch2,
              iWidth,       // +1 = 40 % more pulse width
              iMix,         // added to the mixer
              iFilter,      // replaces the mixer
              iCutoff,      // +1 = three octaves up
              iHighPass,    // the high-pass's input
              iVca,         // replaces the filter
              iAmp,         // replaces the amp's envelope / gate
              iGate,        // above 0.5 starts the envelope, replacing the keys
              iLfoRate,     // +1 = two octaves faster
              iAtten,       // into the attenuator (unpatched: a steady 1)
              numIns };

    struct Patch
    {
        // oscillators
        int   wave1 = saw, wave2 = saw;
        int   octave1 = 0, octave2 = 0;      // -2..2
        float tune = 0.0f;                   // semitones, both
        float detune2 = 0.0f;                // semitones, osc 2
        bool  sync = false;                  // osc 2 restarts with osc 1
        float drift = 0.25f;                 // 0..1
        // mixer
        float mix1 = 0.8f, mix2 = 0.0f, noise = 0.0f;
        // filter
        float cutoff = 1200.0f;              // Hz
        float resonance = 0.2f;              // 0..1, sings above about 0.9
        float drive = 0.25f;                 // 0..1
        float envAmount = 0.35f;             // -1..1, of 8 octaves
        float keyTrack = 0.5f;               // 0, 0.5 or 1
        float highPass = 120.0f;             // Hz (patched only)
        // envelope and amp
        float attack = 0.005f, decay = 0.35f, sustain = 0.6f, release = 0.25f;  // s, s, 0..1, s
        int   vcaMode = vcaEnv;
        bool  retrigger = false;             // restart the envelope on every key
        float velFilter = 0.0f;              // 0..1: softer playing closes the filter
        float velVolume = 0.0f;              // 0..1: softer playing is quieter
        double lfoBeats = 0.0;               // beats for one turn of the LFO at `tempo`; 0 = its own rate
        // LFO
        int   lfoShape = lfoSine;
        float lfoRate = 4.0f;                // Hz
        float lfoPitch = 0.0f, lfoCutoff = 0.0f, lfoWidth = 0.0f;               // 0..1
        // arpeggiator
        bool  arp = false;
        bool  latch = false;                 // keeps the chord; the next one replaces it
        int   arpMode = arpUp;
        int   arpOctaves = 1;                // 1..3
        float arpRate = 4.0f;                // steps per beat (4 = sixteenths)
        float arpGate = 0.6f;                // part of a step the note is held
        float tempo = 120.0f;                // beats per minute
        // a word for the arpeggiator to spell: 0 = nothing, 1..26 = A..Z, 27 = a rest
        std::array<int, 16> word {};
        // playing
        float glide = 0.0f;                  // s
        float bendRange = 2.0f;              // semitones
        float attenuator = 1.0f;             // -5..5
        float volume = 0.7f;                 // 0..1

        std::array<int, numIns> patch = noCables();

        static std::array<int, numIns> noCables() { std::array<int, numIns> a {}; a.fill (-1); return a; }
        void cable (Out from, In to) { patch[(size_t) to] = from; }
    };

    struct Noise
    {
        uint32_t s = 0x9e3779b9u;
        void seed (uint32_t v) { s = v != 0 ? v : 1u; }
        float next()   // -1..1
        {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            return (float) (int32_t) s * 4.6566129e-10f;
        }
    };

    // Band-limited oscillator: naive shape plus polyBLEP / polyBLAMP residuals,
    // so it runs one sample late. An "offset" is the time, in samples, left
    // between the end of a stretch and the sample being made.
    class Osc
    {
    public:
        void reset (double startPhase) { p = startPhase; held = 0.0; now = 0.0; high = true; wrapOffset = -1.0; }

        // syncOffset >= 0: the master wrapped that long before this sample.
        float tick (double dt, int wave, double width, double syncOffset)
        {
            dt = std::min (0.45, std::max (0.0, dt));
            now = 0.0;
            wrapOffset = -1.0;
            if (syncOffset >= 0.0 && syncOffset <= 1.0)
            {
                advance (dt, 1.0 - syncOffset, syncOffset, wave, width);
                const double before = value (wave);
                const double slopeBefore = slope (wave, dt);
                p = 0.0; high = true;
                step (value (wave) - before, syncOffset);
                corner (slope (wave, dt) - slopeBefore, syncOffset);
                advance (dt, syncOffset, 0.0, wave, width);
            }
            else
                advance (dt, 1.0, 0.0, wave, width);

            const double out = held;
            held = value (wave) + now;
            return (float) out;
        }

        double wrapOffset = -1.0;   // >= 0 if this oscillator wrapped during the last tick

    private:
        double value (int wave) const
        {
            if (wave == saw)      return 2.0 * p - 1.0;
            if (wave == triangle) return p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p;
            return high ? 1.0 : -1.0;
        }
        double slope (int wave, double dt) const
        {
            if (wave == saw)      return 2.0 * dt;
            if (wave == triangle) return p < 0.5 ? 4.0 * dt : -4.0 * dt;
            return 0.0;
        }
        void step (double h, double d)     // a jump of h, d samples before this one
        {
            held += h * 0.5 * d * d;
            now  -= h * 0.5 * (1.0 - d) * (1.0 - d);
        }
        void corner (double m, double d)   // a change of slope of m per sample
        {
            held += m * d * d * d / 6.0;
            now  += m * (1.0 - d) * (1.0 - d) * (1.0 - d) / 6.0;
        }
        void advance (double dt, double length, double offset, int wave, double width)
        {
            const double from = p;
            p += dt * length;
            if (dt <= 0.0) return;
            const auto when = [&] (double phase) { return offset + std::min (length, std::max (0.0, (p - phase) / dt)); };
            const bool pulses = wave == square || wave == pulse;

            if (high && p >= width)
            {
                if (pulses) step (-2.0, when (width));
                high = false;
            }
            if (wave == triangle && from < 0.5 && p >= 0.5) corner (-8.0 * dt, when (0.5));
            if (p >= 1.0)
            {
                const double d = when (1.0);
                p -= 1.0;
                wrapOffset = d;
                if (wave == saw)      step (-2.0, d);
                if (wave == triangle) corner (8.0 * dt, d);
                if (pulses && ! high) step (2.0, d);
                high = true;
                if (p >= width) { if (pulses) step (-2.0, offset + (p - width) / dt); high = false; }
            }
        }

        double p = 0.0, held = 0.0, now = 0.0;
        bool high = true;
    };

    // Four transistor stages with global feedback, solved with the trapezoidal rule and
    // Newton's method, so the saturation inside each stage is part of the loop.
    class Ladder
    {
    public:
        // a little charge left in it, so a singing filter starts at once; it dies away otherwise
        void reset() { s.fill (0.0); y.fill (0.0); s[0] = y[0] = 0.2; }

        // g = tan (pi * cutoff / rate); k = feedback, self-oscillating above 4.
        double process (double in, double g, double k)
        {
            for (int it = 0; it < 8; ++it)
            {
                const double tx = std::tanh (in - k * y[3]);
                double t[4];
                for (int i = 0; i < 4; ++i) t[i] = std::tanh (y[i]);

                double f[4], dg[4];
                for (int i = 0; i < 4; ++i)
                {
                    f[i] = y[i] - s[i] - g * ((i == 0 ? tx : t[i - 1]) - t[i]);
                    dg[i] = 1.0 + g * (1.0 - t[i] * t[i]);
                }

                // delta[i] = a[i] + b[i] * delta[3]
                double a = -f[0] / dg[0];
                double b = -g * k * (1.0 - tx * tx) / dg[0];
                double as[4] { a }, bs[4] { b };
                for (int i = 1; i < 4; ++i)
                {
                    const double sub = -g * (1.0 - t[i - 1] * t[i - 1]);
                    as[i] = (-f[i] - sub * as[i - 1]) / dg[i];
                    bs[i] = -sub * bs[i - 1] / dg[i];
                }
                const double last = as[3] / (1.0 - bs[3]);
                double worst = 0.0;
                for (int i = 0; i < 4; ++i)
                {
                    const double d = i == 3 ? last : as[i] + bs[i] * last;
                    y[i] += d;
                    worst = std::max (worst, std::abs (d));
                }
                if (worst < 1.0e-10) break;
            }
            for (int i = 0; i < 4; ++i) s[i] = 2.0 * y[i] - s[i];
            return y[3];
        }

    private:
        std::array<double, 4> s {}, y {};
    };

    // RC-style ADSR: every stage is a charge or discharge curve.
    class Envelope
    {
    public:
        void reset() { level = 0.0; attacking = false; gate = false; }
        void start() { attacking = true; gate = true; }
        void stop()  { attacking = false; gate = false; }

        double tick (double rate, double a, double d, double sus, double r)
        {
            const auto coeff = [rate] (double seconds, double constants)
            { return 1.0 - std::exp (-constants / (std::max (0.0005, seconds) * rate)); };

            if (attacking)
            {
                level += coeff (a, 1.4663) * (1.3 - level);   // reaches 1 after `a`
                if (level >= 1.0) { level = 1.0; attacking = false; }
            }
            else if (gate) level += coeff (d, 5.0) * (sus - level);
            else           level += coeff (r, 5.0) * (0.0 - level);
            if (level < 1.0e-7) level = 0.0;
            return level;
        }

        double level = 0.0;
        bool attacking = false, gate = false;
    };

    // Half-band low-pass that brings the doubled rate back down.
    class Decimator
    {
    public:
        Decimator()
        {
            const double pi = 3.14159265358979323846;
            const auto bessel = [] (double x)
            {
                double sum = 1.0, term = 1.0;
                for (int n = 1; n < 32; ++n) { term *= (x / (2.0 * n)) * (x / (2.0 * n)); sum += term; }
                return sum;
            };
            double total = 0.0;
            for (int i = 0; i < taps; ++i)
            {
                const int m = i - taps / 2;
                const double r = (double) m / (taps / 2);
                const double window = bessel (8.0 * std::sqrt (std::max (0.0, 1.0 - r * r))) / bessel (8.0);
                h[(size_t) i] = (m == 0 ? 0.5 : std::sin (0.5 * pi * m) / (pi * m)) * window;
                total += h[(size_t) i];
            }
            for (auto& v : h) v /= total;
        }
        void reset() { z.fill (0.0); at = 0; }
        void push (double x) { z[(size_t) at] = x; at = (at + 1) % taps; }
        double read() const
        {
            double sum = 0.0;
            for (int i = 0; i < taps; ++i) sum += h[(size_t) i] * z[(size_t) ((at + i) % taps)];
            return sum;
        }

    private:
        static constexpr int taps = 95;
        std::array<double, taps> h {}, z {};
        int at = 0;
    };

    class Synth
    {
    public:
        Patch p;

        void prepare (double sampleRate, uint32_t seed = 1)
        {
            host = sampleRate;
            over = sampleRate < 80000.0 ? 2 : 1;
            rate = sampleRate * over;
            seedValue = seed;
            reset();
        }

        void reset()
        {
            noise.seed (seedValue * 2654435761u + 17u);
            wander.seed (seedValue * 40503u + 99u);
            osc1.reset (0.0); osc2.reset (0.37);
            ladder.reset(); env.reset(); down.reset();
            jack.fill (0.0);
            held = 0; lfoPhase = 0.0; highPassState = 0.0; dcIn = dcOut = 0.0;
            pitch = target = 60.0; started = false; velocity = 0.0; wheel = 0.0; bend = 0.0;
            patchedGate = false; gateCabled = false; sliding = false; amp = 0.0; snap = true; synced = false;
            driftNow.fill (0.0); driftTo.fill (0.0); driftCount = 0;
            chance.seed (seedValue * 69069u + 5u);
            downCount = poolCount = 0; arpWas = false; arpNote = -1; arpStep = noStep; arpPos = 0.0; arpCount = 0; letterAt = -1;
        }

        // ---- keys -------------------------------------------------------------
        void noteOn (int note, int vel)
        {
            if (vel <= 0) { noteOff (note); return; }
            followArpSwitch();
            sliding = false;
            // latched: the first key after all were let go starts a new chord
            const bool fresh = p.latch && downCount == 0;
            take (keysDown, downCount, note);
            add (keysDown, downCount, note);
            velocity = vel / 127.0;
            if (! p.arp) { keyOn (note); return; }
            const bool wasEmpty = poolCount == 0;
            if (fresh) poolCount = 0;
            take (pool, poolCount, note);
            add (pool, poolCount, note);
            if (wasEmpty) startArp();
        }

        void noteOff (int note)
        {
            followArpSwitch();
            take (keysDown, downCount, note);
            if (! p.arp) keyOff (note);
            else if (! p.latch) { take (pool, poolCount, note); if (poolCount == 0) hush(); }
        }

        void allNotesOff() { downCount = poolCount = 0; held = 0; arpNote = -1; env.stop(); }

        // the note the arpeggiator is holding, or -1
        int arpSounding() const { return arpNote; }
        // which letter of the word the arpeggiator is on, or -1
        int arpLetter() const { return poolCount > 0 && p.arp ? letterAt : -1; }

        int wordLength() const
        {
            int n = (int) p.word.size();
            while (n > 0 && p.word[(size_t) (n - 1)] <= 0) --n;
            return n;
        }

        // Semitones above the A under the root: A to G are those notes, H is the next A, and on up.
        static int letterStep (int letter)   // 1..26
        {
            static constexpr int minor[7] = { 0, 2, 3, 5, 7, 8, 10 };
            return 12 * ((letter - 1) / 7) + minor[(letter - 1) % 7];
        }
        void setBend (double minusOneToOne) { bend = minusOneToOne; }
        void setWheel (double zeroToOne) { wheel = zeroToOne; }

        // ---- audio ------------------------------------------------------------
        void render (float* out, int n)
        {
            for (int i = 0; i < n; ++i) out[i] = (float) sample();
        }

        double sample()
        {
            for (int o = 0; o < over; ++o) down.push (tick());
            const double x = over == 2 ? down.read() : jack[numOutsInternal - 1];
            // block DC from the pulse waves, then round off anything over
            const double r = 1.0 - 2.0 * 3.14159265358979323846 * 5.0 / host;
            const double y = x - dcIn + r * dcOut;
            dcIn = x; dcOut = y;
            return softClip (y);
        }

        // lock the arpeggiator to a song position (in beats); call every block while the host plays
        void syncArp (double beats)
        {
            arpPos = beats * std::max (0.25, (double) p.arpRate);
            synced = true;
        }
        void freeArp() { synced = false; }
        // lock the LFO to the song too; call every block while the host plays
        void syncLfo (double beats)
        {
            if (p.lfoBeats <= 0.0) return;
            const double turns = beats / p.lfoBeats;
            lfoPhase = turns - std::floor (turns);
        }

        // ---- the step sequencer's keys: every step strikes the envelope, a slide glides without it ----
        void stepOn (int note, int vel, bool slide)
        {
            velocity = std::min (127, std::max (1, vel)) / 127.0;
            sliding = slide;
            keyOn (note);
            if (! slide && p.patch[iGate] < 0) env.start();
        }
        void stepOff (int note) { keyOff (note); }

        // what the envelope and LFO are doing, for lights on the panel
        double envelopeLevel() const { return env.level; }

    private:
        static constexpr int numOutsInternal = numOuts + 1;   // the last one is the voice itself

        static double softClip (double x)
        {
            const double knee = 0.8;
            const double a = std::abs (x);
            if (a <= knee) return x;
            const double over1 = (a - knee) / (1.0 - knee);
            return std::copysign (knee + (1.0 - knee) * std::tanh (over1), x);
        }

        using Notes = std::array<int, 16>;

        static void take (Notes& list, int& count, int note)
        {
            int w = 0;
            for (int i = 0; i < count; ++i)
                if (list[(size_t) i] != note) list[(size_t) w++] = list[(size_t) i];
            count = w;
        }
        static void add (Notes& list, int& count, int note)   // full: the oldest goes
        {
            if (count == (int) list.size()) take (list, count, list[0]);
            list[(size_t) count++] = note;
        }

        void keyOn (int note)     // the voice's own key, last note first
        {
            const bool wasHeld = held > 0;
            take (stack, held, note);
            add (stack, held, note);
            target = note;
            if (! started || (p.glide <= 0.0f && ! sliding)) { pitch = target; started = true; }
            if (p.patch[iGate] < 0 && (! wasHeld || p.retrigger)) env.start();
        }

        void keyOff (int note)
        {
            if (held == 0) return;
            take (stack, held, note);
            if (held > 0) target = stack[(size_t) (held - 1)];
            else if (p.patch[iGate] < 0) env.stop();
        }

        void hush()
        {
            if (arpNote >= 0) keyOff (arpNote);
            arpNote = -1;
        }

        void followArpSwitch()
        {
            if (p.arp == arpWas) return;
            arpWas = p.arp;
            held = 0; arpNote = -1; env.stop();
            poolCount = 0;
            for (int i = 0; i < downCount; ++i)
            {
                if (p.arp) add (pool, poolCount, keysDown[(size_t) i]);
                else keyOn (keysDown[(size_t) i]);
            }
            startArp();
        }

        void startArp()     // free running, the first step sounds now
        {
            if (! synced) arpPos = 0.0;
            arpStep = noStep; arpCount = 0;
        }

        // where in a line of n the pattern is at step `step`, in the chosen order
        int arpPlace (long step, int n)
        {
            if (p.arpMode == arpRandom) return std::min (n - 1, (int) ((chance.next() * 0.5f + 0.5f) * (float) n));
            if (p.arpMode == arpDown) return (int) (n - 1 - step % n);
            if (p.arpMode == arpUpDown && n > 1)
            {
                const long i = step % (2 * n - 2);
                return (int) (i < n ? i : 2 * n - 2 - i);
            }
            return (int) (step % n);
        }

        // the note for step number `step` of the pattern, or -1 for a rest
        int arpPick (long step)
        {
            letterAt = -1;
            const int octaves = std::min (3, std::max (1, p.arpOctaves));
            if (const int length = wordLength(); length > 0)
            {
                // the word, spelled from the lowest key: with C held every letter is its own note
                const int at = arpPlace (step, length * octaves);
                letterAt = at % length;
                const int letter = p.word[(size_t) letterAt];
                if (letter < 1 || letter > 26) return -1;
                const int root = *std::min_element (pool.begin(), pool.begin() + poolCount);
                return std::min (127, std::max (0, root - 3 + letterStep (letter) + 12 * (at / length)));
            }

            std::array<int, 48> line {};
            int n = 0;
            Notes order = pool;
            if (p.arpMode != arpPlayed) std::sort (order.begin(), order.begin() + poolCount);
            for (int o = 0; o < octaves; ++o)
                for (int i = 0; i < poolCount; ++i)
                    line[(size_t) n++] = std::min (127, order[(size_t) i] + 12 * o);
            return line[(size_t) arpPlace (step, n)];
        }

        void arpTick()
        {
            followArpSwitch();
            if (! p.arp) return;
            if (! p.latch)   // latch let go: keep only what is under the fingers
                for (int i = poolCount - 1; i >= 0; --i)
                {
                    const int note = pool[(size_t) i];
                    if (std::find (keysDown.begin(), keysDown.begin() + downCount, note) == keysDown.begin() + downCount)
                        take (pool, poolCount, note);
                }
            if (poolCount == 0) { hush(); return; }

            const long step = (long) std::floor (arpPos);
            const double into = arpPos - (double) step;
            const double gate = std::min (0.97, std::max (0.05, (double) p.arpGate));
            if (step > arpStep || step < arpStep - 1)   // (a host's small correction backwards is no new step)
            {
                arpStep = step;
                hush();
                if (into < gate)
                {
                    arpNote = arpPick (arpCount++);
                    if (arpNote >= 0) keyOn (arpNote);
                }
            }
            else if (step == arpStep && into >= gate)
                hush();
            arpPos += std::max (1.0, (double) p.tempo) / 60.0 * std::max (0.25, (double) p.arpRate) / rate;
        }

        double in (In which, double normal) const
        {
            const int from = p.patch[(size_t) which];
            return (from >= 0 && from < numOuts) ? jack[(size_t) from] : normal;
        }

        double tick()
        {
            const double pi = 3.14159265358979323846;

            // slow wander: a new target ten times a second
            if (--driftCount <= 0)
            {
                driftCount = (int) (rate * 0.1);
                for (auto& d : driftTo) d = wander.next();
            }
            for (size_t i = 0; i < driftNow.size(); ++i) driftNow[i] += (driftTo[i] - driftNow[i]) * (6.0 / rate);

            arpTick();

            const double ease = snap ? 1.0 : 1.0 - std::exp (-1.0 / (0.003 * rate));
            snap = false;
            cutoffSmooth += (p.cutoff - cutoffSmooth) * ease;
            const double knobs[6] = { p.mix1, p.mix2, p.noise, p.resonance, p.drive, p.volume };
            for (size_t i = 0; i < 6; ++i) soft[i] += (knobs[i] - soft[i]) * ease;

            // glide
            const double glide = sliding ? std::max (0.08, (double) p.glide) : (double) p.glide;
            if (glide > 0.0) pitch += (target - pitch) * (1.0 - std::exp (-3.0 / (glide * rate)));
            else pitch = target;

            // LFO
            const double ownHz = p.lfoBeats > 0.0 ? std::max (1.0, (double) p.tempo) / 60.0 / p.lfoBeats : (double) p.lfoRate;
            const double lfoHz = std::min (rate * 0.4, ownHz * std::pow (2.0, 2.0 * in (iLfoRate, 0.0)));
            lfoPhase += lfoHz / rate;
            lfoPhase -= std::floor (lfoPhase);
            const double lfo = p.lfoShape == lfoSine   ? std::sin (2.0 * pi * lfoPhase)
                             : p.lfoShape == lfoSaw    ? 1.0 - 2.0 * lfoPhase
                             : p.lfoShape == lfoRamp   ? 2.0 * lfoPhase - 1.0
                                                       : (lfoPhase < 0.5 ? 1.0 : -1.0);
            jack[oLfo] = lfo;

            // keys
            const double keys = (pitch - 60.0) / 12.0;
            jack[oKey] = keys;
            jack[oGate] = held > 0 ? 1.0 : 0.0;
            jack[oVelocity] = velocity;
            jack[oWheel] = wheel;
            jack[oAtten] = in (iAtten, 1.0) * p.attenuator;

            // envelope
            if (gateCabled && p.patch[iGate] < 0)   // the cable was pulled: the keys have the envelope again
            {
                if (held > 0) env.start(); else env.stop();
                patchedGate = false;
            }
            gateCabled = p.patch[iGate] >= 0;
            if (gateCabled)
            {
                const bool g = in (iGate, 0.0) > 0.5;
                if (g && ! patchedGate) env.start();
                if (! g && patchedGate) env.stop();
                patchedGate = g;
            }
            const double e = env.tick (rate, p.attack, p.decay, p.sustain, p.release);
            jack[oEnv] = e;

            // oscillators: the wheel adds vibrato on top of the LFO's own amount
            const double depth = (double) p.lfoPitch * p.lfoPitch + wheel * wheel * 0.08;
            const double shared = keys + (p.tune + bend * p.bendRange) / 12.0 + lfo * depth;
            const double oct1 = shared + p.octave1 + driftNow[0] * p.drift * 0.006 + in (iPitch1, 0.0);
            const double oct2 = shared + p.octave2 + p.detune2 / 12.0 + driftNow[1] * p.drift * 0.006 + in (iPitch2, 0.0);
            const double middleC = 261.6255653;
            const double dt1 = middleC * std::pow (2.0, oct1) / rate;
            const double dt2 = middleC * std::pow (2.0, oct2) / rate;

            const double widthMod = 0.4 * (lfo * p.lfoWidth + in (iWidth, 0.0));
            const auto width = [widthMod] (int wave)
            { return std::min (0.96, std::max (0.04, (wave == pulse ? 0.18 : 0.5) + widthMod)); };

            const double o1 = osc1.tick (dt1, p.wave1, width (p.wave1), -1.0);
            const double o2 = osc2.tick (dt2, p.wave2, width (p.wave2), p.sync ? osc1.wrapOffset : -1.0);
            const double nz = noise.next();
            jack[oOsc1] = o1;
            jack[oOsc2] = o2;
            jack[oNoise] = nz;

            const double mix = o1 * soft[0] + o2 * soft[1] + nz * soft[2] + in (iMix, 0.0);
            jack[oMix] = mix;

            // high-pass (only heard through its jack)
            const double hg = std::tan (pi * std::min ((double) p.highPass, rate * 0.45) / rate);
            const double hx = in (iHighPass, 0.0);
            const double v = (hx - highPassState) * hg / (1.0 + hg);
            const double lp = v + highPassState;
            highPassState = lp + v;
            jack[oHighPass] = hx - lp;

            // ladder
            const double octaves = p.envAmount * 8.0 * e
                                 + p.keyTrack * keys
                                 + lfo * p.lfoCutoff * p.lfoCutoff * 5.0
                                 + 3.0 * in (iCutoff, 0.0)
                                 - 4.0 * p.velFilter * (1.0 - velocity)
                                 + driftNow[2] * p.drift * 0.04;
            const double fc = std::min (std::min (20000.0, rate * 0.45),
                                        std::max (12.0, cutoffSmooth * std::pow (2.0, octaves)));
            const double k = 4.4 * soft[3];
            // the louder it sings, the more the stages' saturation flattens it: tune that out
            const double g = std::tan (pi * std::min (rate * 0.46, fc * std::pow (2.0, std::max (0.0, k - 4.0) * 0.075)) / rate);
            const double gain = 0.35 + 2.4 * soft[4] * soft[4];
            // a trace of noise, so a singing filter starts by itself
            const double fin = in (iFilter, mix) * gain + nz * 1.0e-4;
            const double lad = ladder.process (fin, g, k);
            // give back part of the level that resonance and low drive take away
            const double filt = lad * (1.0 + 0.35 * k) / std::sqrt (gain * 1.4);
            jack[oFilter] = filt;

            // amp, with a short ramp so keys and drones do not click
            const double normal = p.vcaMode == vcaDrone ? 1.0 : p.vcaMode == vcaKeys ? jack[oGate] : e;
            const double wanted = std::min (1.0, std::max (0.0, in (iAmp, normal)));
            amp += (wanted - amp) * (1.0 - std::exp (-1.0 / (0.0006 * rate)));
            const double loud = 1.0 - p.velVolume * (1.0 - velocity);
            const double voice = in (iVca, filt) * amp * soft[5] * soft[5] * loud;
            jack[numOutsInternal - 1] = voice;
            return voice;
        }

        double host = 48000.0, rate = 96000.0;
        int over = 2;
        uint32_t seedValue = 1;

        Noise noise, wander;
        Osc osc1, osc2;
        Ladder ladder;
        Envelope env;
        Decimator down;

        std::array<double, numOutsInternal> jack {};
        Notes stack {}, keysDown {}, pool {};
        int held = 0, downCount = 0, poolCount = 0, driftCount = 0;
        Noise chance;
        static constexpr long noStep = -1000000000L;
        bool arpWas = false, synced = false, snap = true, sliding = false;
        int arpNote = -1, letterAt = -1;
        long arpStep = noStep, arpCount = 0;
        double arpPos = 0.0;
        std::array<double, 6> soft {};   // the mixer, resonance, drive and volume, eased
        std::array<double, 3> driftNow {}, driftTo {};
        double pitch = 60.0, target = 60.0, velocity = 0.0, wheel = 0.0, bend = 0.0;
        double lfoPhase = 0.0, highPassState = 0.0, cutoffSmooth = 1200.0, amp = 0.0;
        double dcIn = 0.0, dcOut = 0.0;
        bool started = false, patchedGate = false, gateCabled = false;
    };
}
