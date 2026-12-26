#pragma once

// Cabal, Legion's "Forged" and "Gurdy" models: the physical models of our own two instruments, inside Legion. No recordings.
// Forged's four (a struck body, a swung weapon, a horn section, a bowed or spinning plate) and three of Gurdy's (hurdy-gurdy, shawm, lute).
// The models are the plugins' own code (ForgedModels.h, GurdyEngine.h), run here at Legion's fixed 48 kHz. What each dial does is in LegionModels.h.
// They need more delay memory than a Legion model is given, so each Legion spirit keeps a block of it, made in prepare() and never on the audio thread.
// The struck, swung, bowed, blown and plucked ones are worked out for the note they start on. After that the pitch (bend, glide, vibrato) moves them as a
// tape would: the model's output is read faster or slower. The hurdy-gurdy and the shawm are tuned by the note itself.

#include "legion/engine/engine.h"
#include "ForgedModels.h"
#include "GurdyEngine.h"
#include <algorithm>
#include <cmath>
#include <type_traits>

namespace cnc
{
    enum OrganicKind { okBlow, okSwing, okHorns, okIron, okHurdy, okShawm, okLute };

    constexpr size_t kOrganicMemory = 33000;            // floats (129 KB): the longest of the models' delay lines at the lowest note they are made for
    constexpr int kLuteString = 4096, kLuteRaw = 1024;  // room for the lowest note a lute course is made for, and two octaves of bend
    constexpr float kLowestString = 61.0f;              // about C2: lower notes are read slower
constexpr float kLowestNote = 36.0f;                // the lowest note the horns and the iron are made for

    class OrganicBase : public legion::Engine
    {
    public:
        fgd::Arena* memory = nullptr;                   // set by the spirit after Init; without it the model is silent
        float extraA = 0, extraB = 0;                   // the model's two further controls, -1..1, 0 = the plain value
        void Init (legion_util::BufferAllocator*) override { post_processing_settings.resting_twist = 0.5f; }
        void LoadUserData (const uint8_t*) override {}
    };

    template <int K>
    class OrganicEngine : public OrganicBase
    {
        static constexpr bool forged = K <= okIron, held = K == okHurdy || K == okShawm;
        using Model = std::conditional_t<K == okBlow, fgd::Strike, std::conditional_t<K == okSwing, fgd::Swing, std::conditional_t<K == okHorns, fgd::Brass, std::conditional_t<K == okIron, fgd::Rise, gdy::Voice>>>>;

    public:
        void Reset() override { live = false; count = 0; quiet = 0; tail[0] = tail[1] = 0; }

        void Render (const legion::EngineParameters& p, float* out, float* aux, size_t size, bool* enveloped) override
        {
            *enveloped = ! held;
            std::fill (out, out + size, 0.0f); std::fill (aux, aux + size, 0.0f);
            const bool edge = (p.trigger & legion::TRIGGER_RISING_EDGE) != 0;
            const float colour = unit (p.harmonics), timbre = unit (p.timbre), morph = unit (p.morph), press = unit (p.accent * 1.45f);
            if (memory == nullptr) return;
            // Horns still in the first half of their blow are not started again, they would dip while they swell: they are blown harder for a moment
            const bool lean = K == okHorns && edge && live && t < minLength / 2;
            if (lean) push = 0.8 * press; else if (edge || (held && ! live)) begin (p.note, colour, timbre, morph, press);
            const bool keyDown = (p.trigger & legion::TRIGGER_HIGH) != 0;
            if (live)
            {
                if constexpr (held)
                {
                    float l[kMost] = {}, r[kMost] = {}; const int n = (int) std::min (size, (size_t) kMost);
                    model.f = model.cf = model.tf = gdy::mtof (p.note);        // the note can glide and bend
                    if constexpr (K == okHurdy) { macro[0] = 0.15 + 0.85 * colour; macro[1] = timbre; macro[2] = moved (0.18, extraA); macro[3] = morph; model.lp.lp (48000, 900 + macro[0] * 7000, 0.7); model.renderHurdy (l, r, n, rng); }
                    else { macro[0] = 0.15 + 0.85 * colour; macro[2] = morph; macro[3] = moved (0.25, extraA); model.lp.lp (48000, 1800 + macro[0] * 9000, 0.7); model.renderReed (l, r, n, rng); }
                    for (int i = 0; i < n; ++i) { out[i] = 0.7f * (l[i] + r[i]); aux[i] = l[i] * 1.4f; }
                    if (model.done) live = false;
                }
                else
                {
                    const double rate = std::min (8.0, std::max (0.125, std::exp2 ((p.note - made) / 12.0)));
                    if constexpr (K == okHorns) { if (keyDown && model.t > model.att + model.hold / 2) model.t = model.att + model.hold / 2; }        // a held key holds the chord
                    if constexpr (K == okIron) { const double stay = (model.mode == 0 ? 0.7 : model.mode == 1 ? 0.9 : model.mode == 2 ? 0.12 : 0.85) * model.dur; if (keyDown && (double) model.t > stay) model.t = (long) stay; }     // and keeps the bow or the rotor going
                    float peak = 0;
                    for (size_t i = 0; i < size; ++i)
                    {
                        const float u = (float) place;
                        for (int c = 0; c < 2; ++c)
                        {
                            const float a = past[0][c], b = past[1][c], d = past[2][c], e = past[3][c];
                            const float v = b + 0.5f * u * (d - a + u * (2.0f * a - 5.0f * b + 4.0f * d - e + u * (3.0f * (b - d) + e - a)));
                            (c == 0 ? out : aux)[i] = v + tail[c]; tail[c] *= 0.985f;        // tail: what a new hit cut off, let down in a millisecond or two
                        }
                        peak = std::max (peak, std::fabs (out[i]));
                        for (place += rate; place >= 1.0; place -= 1.0) feed (keyDown);
                    }
                    quiet = peak < 2e-5f ? quiet + (int) size : 0; if (t > minLength && quiet > 2400 && ! (keyDown && (K == okHorns || K == okIron))) live = false;
                }
            }
        }

    private:
        static constexpr int kMost = 64;
        static float unit (float v) { return v > 0 ? v < 1 ? v : 1.0f : 0.0f; }
        // a fixed value moved by an extra control: -1 takes it to 0, +1 to 1
        static double moved (double at, float x) { return x >= 0 ? at + x * (1.0 - at) : at * (1.0 + x); }

        void control() { if constexpr (K == okSwing) model.ctl (dice); else if constexpr (forged) model.ctl(); }

        // one more sample of a model that is read at the pitch's speed
        void feed (bool)
        {
            for (int k = 0; k < 3; ++k) for (int c = 0; c < 2; ++c) past[k][c] = past[k + 1][c];
            float o = 0, x = 0;
            if constexpr (forged)
            {
                double y[4];
                if (count <= 0) { control(); count = fgd::kCR; }
                --count; step (y);
                if (! (std::isfinite (y[0]) && std::isfinite (y[1]) && std::isfinite (y[2]) && std::isfinite (y[3]))) { live = false; y[0] = y[1] = y[2] = y[3] = 0; }
                const double now = level * (1.0 + push); push *= 0.99984;            // gone after about 130 ms
                o = (float) ((y[0] + y[3] + 0.5 * (y[1] + y[2])) * now);
                x = (float) ((y[0] + y[3] + 1.4 * (y[1] - y[2])) * now);
            }
            else if constexpr (K == okLute)
            {
                float l[1] = {}, r[1] = {}; model.renderLute (l, r, 1); o = 0.7f * (l[0] + r[0]); x = l[0] * 1.4f;
            }
            past[3][0] = o; past[3][1] = x; ++t;
        }
        void step (double* y)
        {
            if constexpr (K == okBlow) model.tick (dice, noise, velocity, y);
            else if constexpr (K == okSwing) model.tick (dice, noise, y);
            else if constexpr (forged) model.tick (noise, y);
        }

        void begin (float note, float colour, float timbre, float morph, float press)
        {
            if (live && ! held) { tail[0] += past[1][0]; tail[1] += past[1][1]; }
            memory->reset(); ++strikes; live = true; count = 0; t = 0; quiet = 0; push = 0; velocity = 0.25f + 0.75f * press;
            made = note; if (K == okHorns || K == okIron) made = std::max (kLowestNote, note); if (K == okLute) made = std::max (36.0f, note);
            const std::uint32_t seed = (std::uint32_t) legion_util::Random::state() ^ (strikes * 2654435761u);
            model.~Model(); new (&model) Model();
            if constexpr (forged)
            {
                dice.seed (seed | 1u); noise.seed ((seed ^ 0x9E3779B9u) | 1u); noise.setRate (48000.0);
                fgd::Hit h; h.vel = velocity; h.grit = 1.0; h.pitch = made - 60.0;
                auto set = [&h] (std::initializer_list<double> v) { int i = 0; for (double x : v) h.p[i++] = x; };
                double seconds = 1.0, samples = 48000.0;
                if constexpr (K == okBlow)
                {
                    h.type = fgd::tStrike; h.mode = pick (colour, 7);                                    // Steel, Armour, Wood, Stone, Body, Glass, Drum
                    set ({ 0.45 + 0.5 * press, timbre, 0.3 + 0.65 * press, 0.55, morph, 0.0, moved (0.1 + 0.3 * morph, extraA), 0.05, moved (0.6, extraB), 0.12 });
                    model.init (h, 48000.0, dice, noise, seconds); minLength = 4800;
                }
                else if constexpr (K == okSwing)
                {
                    h.type = fgd::tSwing; h.mode = pick (colour, 6);                                     // Blade, Staff, Chain, Arrow, Cloth, Heavy
                    set ({ timbre, morph, 0.55, moved (0.5, extraA), 0.5, 0.1, moved (0.55, extraB), 0.12 });
                    model.init (h, 48000.0, dice, *memory, samples); minLength = (long) samples;
                }
                else if constexpr (K == okHorns)
                {
                    h.type = fgd::tBrass; h.mode = pick (colour, 3);                                     // Low brass, Horns, Machine
                    h.pitch = made - 38.0 - (h.mode == 1 ? 12.0 : 0.0);
                    set ({ 0.5, 0.3 * (1.0 - press), 0.85, 0.35 + 0.6 * timbre * (0.5 + 0.5 * press), morph, moved (0.55, extraB), 0.0, moved (0.5, extraA), 0.1 });   // a harder hit swells faster
                    model.init (h, 48000.0, dice, *memory, seconds); minLength = (long) (seconds * 48000.0);
                }
                else
                {
                    h.type = fgd::tRise; h.mode = pick (colour, 4);                                      // Bowed, Spin-up, Spin-down, Suck
                    set ({ 0.6, moved (0.5, extraA), moved (0.5, extraB), 0.25, morph, timbre, 0.12 });
                    model.init (h, 48000.0, dice, *memory, samples); minLength = (long) samples;
                }
                level = velocity * std::pow (10.0, fgd::modeGainDb (h.type, h.mode) / 20.0);
                if constexpr (K == okSwing) level *= std::pow (10.0, -7.5 * std::min (2.0, std::max (-2.0, (note - 60.0) / 12.0)) / 20.0);   // a swing is as loud as the cube of its speed: even out the keyboard
            }
            else
            {
                rng.seed (seed | 1u); const double fr = gdy::mtof (made); velocity = 0.3f + 0.7f * press;
                if constexpr (K == okHurdy) { macro[0] = 0.15 + 0.85 * colour; macro[1] = timbre; macro[2] = moved (0.18, extraA); macro[3] = morph; model.initHurdy (48000.0, fr, velocity, macro, rng); }
                else if constexpr (K == okShawm) { macro[0] = 0.15 + 0.85 * colour; macro[1] = timbre; macro[2] = morph; macro[3] = moved (0.25, extraA); model.initReed (48000.0, fr, velocity, macro, false, rng); }
                else
                {
                    macro[0] = colour; macro[1] = timbre; macro[2] = moved (0.22, extraA); macro[3] = morph;
                    float* a = memory->take (kLuteString); float* b = memory->take (kLuteString); float* raw = memory->take (kLuteRaw);
                    if (a == nullptr || b == nullptr || raw == nullptr) { live = false; return; }
                    model.str[0].buf = a; model.str[1].buf = b; model.str[0].cap = model.str[1].cap = kLuteString;
                    model.initLute (48000.0, std::max ((double) kLowestString, fr), velocity, macro, rng, raw);
                }
            }
            if constexpr (! held) { place = 0; for (auto& q : past) q[0] = q[1] = 0; if (live) { for (int k = 0; k < 3; ++k) feed (false); t = 0; } }
        }
        static int pick (float v, int n) { return std::min (n - 1, (int) (v * (float) n)); }

        Model model; bool live = false; int count = 0, quiet = 0; long t = 0, minLength = 4800; std::uint32_t strikes = 0; float velocity = 1; double level = 1.0, push = 0.0;
        fgd::Rng dice; fgd::Noise noise; gdy::Rng rng; double macro[4] = {}; float made = 60, past[4][2] = {}, tail[2] = {}; double place = 0;
    };
}
