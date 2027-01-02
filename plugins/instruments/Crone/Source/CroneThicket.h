#pragma once

// Thicket: Crone's second machine (plain C++, no JUCE). A self-playing percussion and pattern voice. docs/CRONE.md.
//
//   two eight-step sequencers (A and B) that may differ in length
//   A: the note of the oscillator, strikes the amp envelope          B: the note of the modulator, strikes the second envelope
//   oscillator (FM from the modulator) + modulator + ring + noise -> filter (low-pass to band-pass) and wave folder -> amp
//
// Corrupt rewrites steps as the sequencers pass them. The sequence that plays is the engine's own copy of the sixteen step
// dials: a dial or step that is changed replaces that step; what Corrupt made stays until then, and is saved with the project.
// Every patch point is "normalled": a cable into an input replaces or moves the usual connection.

#include "CroneDsp.h"
#include <atomic>
#include <cstdlib>
#include <string>

namespace crone::thk
{
    constexpr int kSteps = 8;

    enum Out { oOsc, oMod, oRing, oNoise, oFilter, oFolder, oEnvA, oEnvB, oSeqA, oSeqB, oTrigA, oTrigB, numOuts };
    enum In { iPitch,      // +1 = one octave up
              iModPitch,
              iFm,         // added to the FM amount
              iNoise,      // replaces the noise
              iFilterIn,   // replaces the mix into the filter
              iCutoff,     // +1 = three octaves up
              iFold,
              iBias,
              iBlend,
              iAmp,        // replaces envelope A at the amp
              iTrigA,      // above 0.5 strikes envelope A, instead of sequencer A
              iTrigB,
              iCorrupt,    // added to Corrupt
              numIns };

    enum Order { foldFirst, sideBySide, filterFirst };

    struct Patch
    {
        float pitch = 48.0f, modPitch = 55.0f;      // MIDI notes of the lowest step
        int   wave = 0, modWave = 0;                // sine, triangle, square
        float fm = 0.0f, ring = 0.0f, noise = 0.0f; // 0..1
        float osc = 0.8f, mod = 0.0f;               // 0..1
        float fold = 0.2f, bias = 0.0f;             // 0..1, -1..1
        float cutoff = 2000.0f, resonance = 0.2f;
        float band = 0.0f;                          // 0 = low-pass, 1 = band-pass
        int   order = foldFirst;
        float blend = 0.5f;                         // 0 = the filter's path, 1 = the folder's
        float decayA = 0.25f, decayB = 0.2f;        // s
        float envFm = 0.0f, envPitch = 0.0f, envCutoff = 0.3f, envFold = 0.0f;   // envelope B, -1..1 (cutoff, pitch) or 0..1
        float rangeA = 12.0f, rangeB = 12.0f;       // semitones from the lowest to the highest step
        int   lengthA = 8, lengthB = 8;
        float corrupt = 0.0f;                       // 0..1: below the middle notes only, above it the steps too
        int   scale = 2;                            // 0 = not quantised
        float stepsPerBeat = 4.0f;
        float tempo = 120.0f;
        float volume = 0.7f;
        std::array<int, numIns> patch = noCables();

        static std::array<int, numIns> noCables() { std::array<int, numIns> a {}; a.fill (-1); return a; }
        void cable (Out from, In to) { patch[(size_t) to] = from; }
    };

    // semitones of each scale, as a twelve-bit set
    constexpr int kScales[] = { 0xfff, 0xfff, 0xab5, 0x5ad, 0x4a9, 0x5ab, 0x555 };   // off, chromatic, major, minor, pentatonic, phrygian, whole tone

    inline double quantise (double semitones, int scale)
    {
        if (scale <= 0) return semitones;
        const int set = kScales[std::min (scale, 6)];
        const int n = (int) std::floor (semitones + 0.5);
        for (int d = 0; d < 12; ++d)
        {
            if (set & (1 << ((((n - d) % 12) + 12) % 12))) return n - d;
            if (set & (1 << ((((n + d) % 12) + 12) % 12))) return n + d;
        }
        return n;
    }

    // The sequence as it plays. Atomics: the window reads it while it runs, and a project writes it while loading.
    struct Sequence
    {
        std::array<std::atomic<float>, kSteps> value {}, seenValue {};   // 0..1
        std::atomic<int> bits { 255 }, seenBits { 255 };
        Sequence() { for (auto& v : value) v.store (0.0f); for (auto& v : seenValue) v.store (-1.0f); }
    };

    class Voice
    {
    public:
        Patch p;
        std::array<Sequence, 2> seq;
        std::array<int, 2> pos { { -1, -1 } };      // the step each sequencer is on

        // the step dials and gate bits, every block: only what changed replaces what plays
        void take (int s, const float* values, int bits)
        {
            auto& q = seq[(size_t) s];
            for (int i = 0; i < kSteps; ++i)
                if (const float v = values[i]; v != q.seenValue[(size_t) i].load()) { q.seenValue[(size_t) i].store (v); q.value[(size_t) i].store (v); }
            if (const int seen = q.seenBits.load(); bits != seen) { const int diff = (bits ^ seen) & 255; q.bits.store ((q.bits.load() & ~diff) | (bits & diff)); q.seenBits.store (bits); }
        }
        // the window, on the step that plays (it may differ from its dial after Corrupt)
        void setStep (int s, int i, float v) { seq[(size_t) (s & 1)].value[(size_t) (i & 7)].store (std::clamp (v, 0.0f, 1.0f)); }
        void setBit (int s, int i, bool on)
        {
            auto& q = seq[(size_t) (s & 1)];
            const int mask = 1 << (i & 7);
            q.bits.store ((q.bits.load() & ~mask) | (on ? mask : 0));
        }
        void restore()        // back to what the dials say
        {
            for (auto& q : seq) { for (int i = 0; i < kSteps; ++i) q.value[(size_t) i].store (std::max (0.0f, q.seenValue[(size_t) i].load())); q.bits.store (q.seenBits.load()); }
        }
        void rotate (int s)   // every step moves one on, round the length
        {
            auto& q = seq[(size_t) s];
            const int n = s == 0 ? p.lengthA : p.lengthB;
            if (n < 2) return;
            const float last = q.value[(size_t) (n - 1)].load();
            const int bits = q.bits.load();
            int turned = bits;
            for (int i = n - 1; i >= 0; --i)
            {
                const int from = (i + n - 1) % n;
                turned = (turned & ~(1 << i)) | (((bits >> from) & 1) << i);
                if (i > 0) q.value[(size_t) i].store (q.value[(size_t) (i - 1)].load());
            }
            q.value[0].store (last);
            q.bits.store (turned);
        }

        std::string save() const
        {
            std::string s;
            for (const auto& q : seq)
            {
                s += std::to_string (q.bits.load()) + "," + std::to_string (q.seenBits.load());
                for (int i = 0; i < kSteps; ++i)
                    s += "," + std::to_string ((int) std::lround (q.value[(size_t) i].load() * 10000.0f))
                       + "," + std::to_string ((int) std::lround (q.seenValue[(size_t) i].load() * 10000.0f));
                s += ";";
            }
            return s;
        }
        void load (const std::string& text)
        {
            const char* at = text.c_str();
            const auto next = [&at] (long fallback)
            {
                char* end = nullptr;
                const long v = std::strtol (at, &end, 10);
                if (end == at) return fallback;
                at = end;
                while (*at == ',' || *at == ';') ++at;
                return v;
            };
            if (text.empty()) return;
            for (auto& q : seq)
            {
                q.bits.store ((int) next (255) & 255); q.seenBits.store ((int) next (255) & 255);
                for (int i = 0; i < kSteps; ++i)
                {
                    q.value[(size_t) i].store (std::clamp ((float) next (0) / 10000.0f, 0.0f, 1.0f));
                    // (as the dials will read: a step dial is a whole percent)
                    q.seenValue[(size_t) i].store ((float) std::lround ((double) next (0) / 100.0) * 0.01f);
                }
            }
        }

        void prepare (double sampleRate, uint32_t seed)
        {
            host = sampleRate;
            over = sampleRate < 80000.0 ? 2 : 1;
            rate = sampleRate * over;
            seedValue = seed;
            reset();
        }
        void reset()
        {
            noise.seed (seedValue * 2654435761u + 5u);
            chance.seed (seedValue * 69069u + 11u);
            down.reset();
            jack.fill (0.0);
            phase = modPhase = 0.0; ic1 = ic2 = 0.0; envA = envB = 0.0; attackA = attackB = false; strikeA = strikeB = false;
            dcIn = dcOut = 0.0; pitchA = p.pitch; pitchB = p.modPitch; cvA = cvB = 0.0; gateA = gateB = 0.0;
            pos = { { -1, -1 } }; clockStep = noStep; clock = 0.0; running = false;
        }

        // `on`: the sequencers run. With `song` the place comes from the host's beats, else from their own count.
        void transport (bool on, bool song, double beats)
        {
            if (on && ! running) { clock = 0.0; clockStep = noStep; }
            if (! on) { pos = { { -1, -1 } }; clockStep = noStep; }
            running = on; fromSong = on && song;
            if (fromSong) clock = beats * std::max (0.25, (double) p.stepsPerBeat);
        }
        void setTranspose (int semitones) { transpose = semitones; }
        void strike (double strength) { strikeA = strikeB = true; velocity = strength; }   // a key or the window

        double sample()
        {
            if (running)
            {
                const auto step = (long long) std::floor (clock + 1.0e-6);
                if (clockStep == noStep || step > clockStep || step < clockStep - 1) advance (step);   // (a small correction backwards is no new step)
                clock += std::max (1.0, (double) p.tempo) / 60.0 * std::max (0.25, (double) p.stepsPerBeat) / host;
            }
            for (int o = 0; o < over; ++o) down.push (tick());
            const double x = over == 2 ? down.read() : last;
            const double y = x - dcIn + (1.0 - 2.0 * kPi * 8.0 / host) * dcOut;
            dcIn = x; dcOut = y;
            return std::tanh (y);
        }

        double envelope() const { return envA; }

    private:
        static constexpr double kPi = 3.14159265358979323846;
        static constexpr long long noStep = -0x7fffffffffffll;

        double random() { return 0.5 + 0.5 * (double) chance.next(); }

        void advance (long long step)
        {
            clockStep = step;
            const double corrupt = std::clamp ((double) p.corrupt + in (iCorrupt, 0.0), 0.0, 1.0);
            for (int s = 0; s < 2; ++s)
            {
                auto& q = seq[(size_t) s];
                const int n = std::clamp (s == 0 ? p.lengthA : p.lengthB, 1, kSteps);
                const int i = (int) (((step % n) + n) % n);
                pos[(size_t) s] = i;
                if (corrupt > 0.0)
                {
                    // the note first; past the middle of the dial the step itself may flip
                    if (random() < std::min (1.0, corrupt * 2.0) * 0.5) q.value[(size_t) i].store ((float) random());
                    if (corrupt > 0.5 && random() < (corrupt - 0.5) * 0.5) q.bits.store (q.bits.load() ^ (1 << i));
                }
                const bool on = (q.bits.load() >> i) & 1;
                const double v = q.value[(size_t) i].load();
                if (on)
                {
                    const double range = s == 0 ? p.rangeA : p.rangeB;
                    (s == 0 ? cvA : cvB) = v * range / 12.0;
                    (s == 0 ? pitchA : pitchB) = (s == 0 ? p.pitch : p.modPitch) + quantise (v * range, p.scale);
                    (s == 0 ? gateA : gateB) = 0.005 * host * over;
                    if (s == 0) { if (p.patch[iTrigA] < 0) { strikeA = true; velocity = 1.0; } }
                    else if (p.patch[iTrigB] < 0) strikeB = true;
                }
            }
        }

        double in (In j, double otherwise) const { const int o = p.patch[(size_t) j]; return o < 0 ? otherwise : jack[(size_t) o]; }

        static double wave (int shape, double t)
        {
            if (shape == 1) return t < 0.5 ? 4.0 * t - 1.0 : 3.0 - 4.0 * t;
            if (shape == 2) return std::tanh (12.0 * std::sin (2.0 * kPi * t));
            return std::sin (2.0 * kPi * t);
        }
        static double hz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }
        double folded (double x, double amount, double bias) const
        {
            const double drive = 1.0 + 7.0 * amount;
            return std::sin (0.5 * kPi * (x * drive + bias)) - std::sin (0.5 * kPi * bias);
        }
        // one step of the state-variable filter, low-pass blended to band-pass
        double filtered (double x, double g, double k)
        {
            const double v1 = (ic1 + g * (x - ic2)) / (1.0 + g * (g + k));
            const double v2 = ic2 + g * v1;
            ic1 = std::tanh (2.0 * v1 - ic1);
            ic2 = 2.0 * v2 - ic2;
            return v2 * (1.0 - p.band) + v1 * p.band * 1.4;
        }

        double tick()
        {
            // cabled triggers strike on the way up
            const bool highA = p.patch[iTrigA] >= 0 && in (iTrigA, 0.0) > 0.5, highB = p.patch[iTrigB] >= 0 && in (iTrigB, 0.0) > 0.5;
            if (highA && ! wasA) { strikeA = true; velocity = 1.0; }
            if (highB && ! wasB) strikeB = true;
            wasA = highA; wasB = highB;
            if (strikeA) { attackA = true; strikeA = false; }
            if (strikeB) { attackB = true; strikeB = false; }
            const auto run = [this] (double& e, bool& attack, double peak, double decay)
            {
                if (attack) { e += 1.0 / (0.001 * rate); if (e >= peak) { e = peak; attack = false; } }
                else e *= std::exp (-6.9 / (std::max (0.005, decay) * rate));
                if (e < 1.0e-6 && ! attack) e = 0.0;
            };
            run (envA, attackA, velocity, p.decayA);
            run (envB, attackB, 1.0, p.decayB);

            const double bend = p.envPitch * envB * 36.0;
            const double modF = std::min (0.4 * rate, hz (pitchB + transpose + 12.0 * in (iModPitch, 0.0)));
            modPhase += modF / rate; modPhase -= std::floor (modPhase);
            const double mod = wave (p.modWave, modPhase);
            const double fm = std::clamp (p.fm + p.envFm * envB + in (iFm, 0.0), 0.0, 2.0);
            const double f = std::min (0.4 * rate, hz (pitchA + transpose + bend + 12.0 * in (iPitch, 0.0)));
            phase += f * std::max (-2.0, 1.0 + 3.0 * fm * mod) / rate; phase -= std::floor (phase);
            const double osc = wave (p.wave, phase);
            const double ring = osc * mod;
            const double hiss = in (iNoise, noise.next());
            const double mix = 0.6 * (p.osc * osc + p.mod * mod + p.ring * ring + p.noise * hiss);

            const double octaves = 3.0 * in (iCutoff, 0.0) + 5.0 * p.envCutoff * envB;
            const double fc = std::clamp ((double) p.cutoff * std::pow (2.0, octaves), 20.0, 0.45 * rate);
            const double g = std::tan (kPi * fc / rate), k = 2.0 - 1.98 * std::clamp ((double) p.resonance, 0.0, 1.0);
            const double fold = std::clamp (p.fold + p.envFold * envB + in (iFold, 0.0), 0.0, 1.5);
            const double bias = std::clamp (p.bias + in (iBias, 0.0), -1.5, 1.5);
            const double blend = std::clamp (p.blend + in (iBlend, 0.0), 0.0, 1.0);

            const double toFilter = in (iFilterIn, mix);
            double low = 0.0, bent = 0.0;
            if (p.order == foldFirst)        { bent = folded (mix, fold, bias); low = filtered (in (iFilterIn, bent), g, k); }
            else if (p.order == filterFirst) { low = filtered (toFilter, g, k); bent = folded (low, fold, bias); }
            else                             { low = filtered (toFilter, g, k); bent = folded (mix, fold, bias); }
            const double out = low * (1.0 - blend) + bent * blend * 0.7;
            const double amp = std::max (0.0, in (iAmp, envA));
            last = out * amp * p.volume * p.volume * 1.4;

            jack[oOsc] = osc; jack[oMod] = mod; jack[oRing] = ring; jack[oNoise] = hiss;
            jack[oFilter] = low; jack[oFolder] = bent; jack[oEnvA] = envA; jack[oEnvB] = envB;
            jack[oSeqA] = cvA; jack[oSeqB] = cvB;
            jack[oTrigA] = gateA > 0.0 ? 1.0 : 0.0; jack[oTrigB] = gateB > 0.0 ? 1.0 : 0.0;
            if (gateA > 0.0) gateA -= 1.0;
            if (gateB > 0.0) gateB -= 1.0;
            return last;
        }

        Noise noise, chance;
        Decimator down;
        std::array<double, numOuts> jack {};
        double host = 48000.0, rate = 96000.0, last = 0.0;
        int over = 2;
        uint32_t seedValue = 1;
        double phase = 0.0, modPhase = 0.0, ic1 = 0.0, ic2 = 0.0, envA = 0.0, envB = 0.0;
        double dcIn = 0.0, dcOut = 0.0, pitchA = 48.0, pitchB = 55.0, cvA = 0.0, cvB = 0.0, gateA = 0.0, gateB = 0.0, clock = 0.0, velocity = 1.0;
        long long clockStep = noStep;
        int transpose = 0;
        bool attackA = false, attackB = false, strikeA = false, strikeB = false, running = false, fromSong = false, wasA = false, wasB = false;
    };
}
