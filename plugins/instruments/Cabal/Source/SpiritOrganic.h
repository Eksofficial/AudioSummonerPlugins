#pragma once

// Cabal, Legion's "Forged" and "Gurdy" models: the physical models of our own two instruments, inside Legion. No recordings.
// Forged's four (a struck body, a swung weapon, a horn section, a bowed or spinning plate) and three of Gurdy's (hurdy-gurdy, shawm, lute).
// The models are the plugins' own code (ForgedModels.h, GurdyEngine.h), run here at Legion's fixed 48 kHz. What each dial does is in LegionModels.h.
// They need more delay memory than a Legion model is given, so each Legion spirit keeps a block of it, made in prepare() and never on the audio thread.

#include "legion/engine/engine.h"
#include "ForgedModels.h"
#include "GurdyEngine.h"
#include <algorithm>
#include <cmath>
#include <type_traits>

namespace cnc
{
    enum OrganicKind { okBlow, okSwing, okHorns, okIron, okHurdy, okShawm, okLute };

    constexpr size_t kOrganicMemory = 98000;            // floats: 1.2 s at 48 kHz and the players' bores
    constexpr int kLuteString = 8192, kLuteRaw = 2048;  // room for the lowest note a lute course plays here (30 Hz), and two octaves of bend
    constexpr float kLowestString = 30.0f;

    class OrganicBase : public legion::Engine
    {
    public:
        fgd::Arena* memory = nullptr;                   // set by the spirit after Init; without it the model is silent
        void Init (legion_util::BufferAllocator*) override { post_processing_settings.resting_twist = 0.5f; }
        void LoadUserData (const uint8_t*) override {}
    };

    template <int K>
    class OrganicEngine : public OrganicBase
    {
        static constexpr bool forged = K <= okIron, held = K == okHurdy || K == okShawm;
        using Model = std::conditional_t<K == okBlow, fgd::Strike, std::conditional_t<K == okSwing, fgd::Swing, std::conditional_t<K == okHorns, fgd::Brass, std::conditional_t<K == okIron, fgd::Rise, gdy::Voice>>>>;

    public:
        void Reset() override { live = false; count = 0; quiet = 0; }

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
            if (! live) return;
            float peak = 0;
            if constexpr (forged)
            {
                double y[4];
                for (size_t i = 0; i < size; ++i)
                {
                    if (count <= 0) { control(); count = fgd::kCR; }
                    --count; step (y);
                    if (! (std::isfinite (y[0]) && std::isfinite (y[1]) && std::isfinite (y[2]) && std::isfinite (y[3]))) { live = false; return; }
                    const double now = level * (1.0 + push); push *= 0.99984;            // gone after about 130 ms
                    out[i] = (float) ((y[0] + y[3] + 0.5 * (y[1] + y[2])) * now);
                    aux[i] = (float) ((y[0] + y[3] + 1.4 * (y[1] - y[2])) * now);
                    peak = std::max (peak, std::fabs (out[i]));
                }
                t += (long) size; quiet = peak < 2e-5f ? quiet + (int) size : 0; if (t > minLength && quiet > 2400) live = false;
            }
            else
            {
                float l[kMost] = {}, r[kMost] = {}; const int n = (int) std::min (size, (size_t) kMost);
                if constexpr (held) model.f = model.cf = model.tf = gdy::mtof (p.note);        // the note can glide and bend
                if constexpr (K == okHurdy) { macro[0] = 0.15 + 0.85 * colour; macro[1] = timbre; macro[3] = morph; model.lp.lp (48000, 900 + macro[0] * 7000, 0.7); model.renderHurdy (l, r, n, rng); }
                if constexpr (K == okShawm) { macro[0] = 0.15 + 0.85 * colour; macro[2] = morph; model.lp.lp (48000, 1800 + macro[0] * 9000, 0.7); model.renderReed (l, r, n, rng); }
                if constexpr (K == okLute) model.renderLute (l, r, n);
                for (int i = 0; i < n; ++i) { out[i] = 0.7f * (l[i] + r[i]); aux[i] = l[i] * 1.4f; }
                if (model.done) live = false;
            }
        }

    private:
        static constexpr int kMost = 64;
        static float unit (float v) { return v > 0 ? v < 1 ? v : 1.0f : 0.0f; }

        void control() { if constexpr (K == okSwing) model.ctl (dice); else if constexpr (forged) model.ctl(); }
        void step (double* y)
        {
            if constexpr (K == okBlow) model.tick (dice, noise, velocity, y);
            else if constexpr (K == okSwing) model.tick (dice, noise, y);
            else if constexpr (forged) model.tick (noise, y);
        }

        void begin (float note, float colour, float timbre, float morph, float press)
        {
            memory->reset(); ++strikes; live = true; count = 0; t = 0; quiet = 0; push = 0; velocity = 0.25f + 0.75f * press;
            const std::uint32_t seed = (std::uint32_t) legion_util::Random::state() ^ (strikes * 2654435761u);
            model.~Model(); new (&model) Model();
            if constexpr (forged)
            {
                dice.seed (seed | 1u); noise.seed ((seed ^ 0x9E3779B9u) | 1u); noise.setRate (48000.0);
                fgd::Hit h; h.vel = velocity; h.grit = 1.0; h.pitch = note - 60.0;
                auto set = [&h] (std::initializer_list<double> v) { int i = 0; for (double x : v) h.p[i++] = x; };
                double seconds = 1.0, samples = 48000.0;
                if constexpr (K == okBlow)
                {
                    h.type = fgd::tStrike; h.mode = pick (colour, 7);                                    // Steel, Armour, Wood, Stone, Body, Glass, Drum
                    set ({ 0.45 + 0.5 * press, timbre, 0.3 + 0.65 * press, 0.55, morph, 0.0, 0.1 + 0.3 * morph, 0.05, 0.6, 0.12 });
                    model.init (h, 48000.0, dice, noise, seconds); minLength = 4800;
                }
                else if constexpr (K == okSwing)
                {
                    h.type = fgd::tSwing; h.mode = pick (colour, 6);                                     // Blade, Staff, Chain, Arrow, Cloth, Heavy
                    set ({ timbre, morph, 0.55, 0.5, 0.5, 0.1, 0.55, 0.12 });
                    model.init (h, 48000.0, dice, *memory, samples); minLength = (long) samples;
                }
                else if constexpr (K == okHorns)
                {
                    h.type = fgd::tBrass; h.mode = pick (colour, 3);                                     // Low brass, Horns, Machine
                    h.pitch = note - 38.0 - (h.mode == 1 ? 12.0 : 0.0);
                    set ({ 0.5, 0.3 * (1.0 - press), 0.85, 0.35 + 0.6 * timbre * (0.5 + 0.5 * press), morph, 0.55, 0.0, 0.5, 0.1 });   // a harder hit swells faster
                    model.init (h, 48000.0, dice, *memory, seconds); minLength = (long) (seconds * 48000.0);
                }
                else
                {
                    h.type = fgd::tRise; h.mode = pick (colour, 4);                                      // Bowed, Spin-up, Spin-down, Suck
                    set ({ 0.6, 0.5, 0.5, 0.25, morph, timbre, 0.12 });
                    model.init (h, 48000.0, dice, *memory, samples); minLength = (long) samples;
                }
                level = velocity * std::pow (10.0, fgd::modeGainDb (h.type, h.mode) / 20.0);
                if constexpr (K == okSwing) level *= std::pow (10.0, -7.5 * std::min (2.0, std::max (-2.0, (note - 60.0) / 12.0)) / 20.0);   // a swing is as loud as the cube of its speed: even out the keyboard
            }
            else
            {
                rng.seed (seed | 1u); const double fr = gdy::mtof (note); velocity = 0.3f + 0.7f * press;
                if constexpr (K == okHurdy) { macro[0] = 0.15 + 0.85 * colour; macro[1] = timbre; macro[2] = 0.18; macro[3] = morph; model.initHurdy (48000.0, fr, velocity, macro, rng); }
                else if constexpr (K == okShawm) { macro[0] = 0.15 + 0.85 * colour; macro[1] = timbre; macro[2] = morph; macro[3] = 0.25; model.initReed (48000.0, fr, velocity, macro, false, rng); }
                else
                {
                    macro[0] = colour; macro[1] = timbre; macro[2] = 0.22; macro[3] = morph;
                    float* a = memory->take (kLuteString); float* b = memory->take (kLuteString); float* raw = memory->take (kLuteRaw);
                    if (a == nullptr || b == nullptr || raw == nullptr) { live = false; return; }
                    model.str[0].buf = a; model.str[1].buf = b; model.str[0].cap = model.str[1].cap = kLuteString;
                    model.initLute (48000.0, std::max ((double) kLowestString, fr), velocity, macro, rng, raw);
                }
            }
        }
        static int pick (float v, int n) { return std::min (n - 1, (int) (v * (float) n)); }

        Model model; bool live = false; int count = 0, quiet = 0; long t = 0, minLength = 4800; std::uint32_t strikes = 0; float velocity = 1; double level = 1.0, push = 0.0;
        fgd::Rng dice; fgd::Noise noise; gdy::Rng rng; double macro[4] = {};
    };
}
