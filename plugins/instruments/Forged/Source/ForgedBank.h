#pragma once

// Forged: the generator types, their modes and knobs, the pad bank (16 pads of up to 4 layers) and the factory pads.

#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>
#include "ForgedCore.h"

namespace fgd
{
    enum Type { tStrike = 0, tSwing, tBrass, tRise, kNumTypes };
    constexpr int kMaxKnobs = 10, kLayers = 4, kPads = 16;
    constexpr float kMaxDelayMs = 8000.0f, kMaxBeats = 16.0f;   // one limit for a layer's Delay everywhere (window, edits, loading)
    constexpr int kMaxTakes = 16, kChokeGroups = 8;

    struct Knob { const char* id; const char* name; float def; const char* help; };
    struct TypeInfo { const char* name; int nModes; const char* modes[8]; int nKnobs; Knob knobs[kMaxKnobs]; const char* how; unsigned hide[8]; };
    // hide[mode]: a bit for each knob that does nothing in that mode (the window hides it)

    inline const TypeInfo& typeInfo (int t)
    {
        static const TypeInfo T[kNumTypes] = {
            { "Strike", 7, { "Steel", "Armor", "Wood", "Stone", "Body", "Glass", "Drum" }, 10, {
                { "force",  "Force",    0.8f,  "How fast the striker arrives." },
                { "size",   "Size",     0.5f,  "How big the struck object is: lower and heavier as it grows." },
                { "hard",   "Hardness", 0.65f, "How hard the striker is: a soft fist or mallet, up to a steel edge." },
                { "weight", "Weight",   0.5f,  "How heavy the striker is, from a dagger to a falling boulder." },
                { "ring",   "Ring",     0.5f,  "How long the object rings." },
                { "bounce", "Bounce",   0.2f,  "Lets the striker fall back and strike again." },
                { "rattle", "Rattle",   0.25f, "Loose parts that rattle against the object." },
                { "crush",  "Crush",    0.2f,  "How easily the object cracks, splinters or shatters." },
                { "punch",  "Punch",    0.4f,  "The low thump of the blow: the air and the body pushed at once, a short drop in pitch under the hit." },
                { "grit",   "Grit",     0.2f,  "Saturation on the layer." } },
              "Two objects collide: a striker with its own mass, speed and hardness meets a body with dozens of resonances. The contact force is solved every sample, so harder and faster hits come out brighter, loose parts rattle against the body, and brittle objects crack and throw debris that bounces.",
              { 1u << 7, 0, 0, 0, 1u << 6, 0, 1u << 7, 0 } },   // Crush: steel bends and a drum head holds; Rattle: a body has no loose parts
            { "Swing", 6, { "Blade", "Staff", "Chain", "Arrow", "Cloth", "Heavy" }, 8, {
                { "speed",   "Speed",   0.65f, "How fast the object moves through the air." },
                { "length",  "Length",  0.4f,  "How long the swing lasts." },
                { "size",    "Size",    0.45f, "How thick and long the object is: thicker means lower." },
                { "whistle", "Whistle", 0.5f,  "How clean and tonal the vortex whistle is, against rough wake noise." },
                { "pass",    "Pass-by", 0.2f,  "How close it passes your ear, with the Doppler shift that brings." },
                { "spin",    "Spin",    0.0f,  "0 is one arc. Turn it up for a continuous spin. On an arrow: how fast the fletching spins and flutters." },
                { "ring",    "Ring",    0.35f, "How much the air rattles the object itself: blade ring, chain links, flapping cloth." },
                { "grit",    "Grit",    0.1f,  "Saturation on the layer." } },
              "Air flowing past the object sheds vortices: each part along its length whistles at a pitch set by its speed and thickness, with a turbulent wake behind it. The swing's path sets the speed of every part, the sound passes your ear with a real Doppler shift, and the turbulence shakes the object itself.", {} },
            { "Brass", 3, { "Low brass", "Horns", "Machine" }, 9, {
                { "root",    "Root",    0.43f, "The section's lowest note." },
                { "swell",   "Swell",   0.2f,  "How slowly the section swells in." },
                { "length",  "Length",  0.4f,  "How long the note is held." },
                { "blow",    "Blow",    0.75f, "How hard the players blow: louder and brassier, up to the cracking blare of fortissimo." },
                { "growl",   "Growl",   0.3f,  "The players growl into their instruments." },
                { "section", "Section", 0.75f, "How many players, spread over octaves and a fifth." },
                { "drop",    "Drop",    0.0f,  "The section falls off the note at the end, up to an octave, and holds a little longer to fall." },
                { "bell",    "Bell",    0.5f,  "How bright the bells are." },
                { "grit",    "Grit",    0.3f,  "Saturation on the layer." } },
              "A brass section built from physical models: each player's lips buzz against the air in a tube, the tube's resonance picks the note, and loud playing steepens the sound wave inside the bore until it blares. Machine plays the section into a resonant steel tank that rings with it.", {} },
            { "Rise", 4, { "Bowed", "Spin-up", "Spin-down", "Suck" }, 7, {
                { "length",  "Length",  0.4f,  "How long the rise lasts." },
                { "range",   "Range",   0.5f,  "How far it climbs or falls." },
                { "air",     "Air",     0.5f,  "How much rushing air is in it." },
                { "pulse",   "Pulse",   0.35f, "Bow strokes, rotor blades or the pumping of the air: how fast it pulses." },
                { "tension", "Tension", 0.5f,  "How late the rise saves its push." },
                { "tone",    "Tone",    0.55f, "How bright it gets. For a rotor, how sharp its blades sound and how big its casing is." },
                { "grit",    "Grit",    0.2f,  "Saturation on the layer." } },
              "Bowed: a bow drawn harder and faster across a metal plate until it screams. Spin-up and Spin-down: a rotor spinning up or winding down inside a ringing steel casing. Suck: air drawn faster and faster through a pipe, stopped dead at the end.", {} },
        };
        return T[clampv (t, 0, kNumTypes - 1)];
    }

    // the level that puts each type and mode at about the same loudness with its knobs at their defaults (dB, measured offline
    // on the dry voice at 48 kHz: hits and brass at about -24 LUFS, risers -27, swings -30 at Volume 30; tests/forged_test.cpp
    // prints each mode's loudness); the pads' own levels then set the contrast
    inline double modeGainDb (int type, int mode)
    {
        static const double g[kNumTypes][8] = {
            { -6.0,  1.0, 11.5,  6.5,  9.5, -2.0, 16.5, 0 },   // Strike: Steel Armor Wood Stone Body Glass Drum
            { 27.0, 30.5, 24.0, 13.5, 19.5, 31.5, 0,    0 },   // Swing: Blade Staff Chain Arrow Cloth Heavy (a swing sits about 6 dB under a hit)
            { -3.0, -4.0, -5.5, 0,    0,    0,    0,    0 },   // Brass: Low brass Horns Machine
            { 24.5, -1.0,  2.5, 10.0, 0,    0,    0,    0 } }; // Rise: Bowed Spin-up Spin-down Suck
        return g[clampv (type, 0, kNumTypes - 1)][clampv (mode, 0, 7)];
    }

    struct Layer
    {
        int type = tStrike, mode = 0;
        bool on = true, solo = false;
        bool land = false;     // starts where the pad's riser ends (its Delay is then added after that)
        bool sync = false;     // Delay in beats of the host's tempo
        float lvl = 0.8f, dly = 0.0f, beats = 0.0f, pitch = 0.0f, az = 0.0f, spread = 0.1f;
        int move = 0;
        float send = 0.25f;
        float p[kMaxKnobs] {};
        Layer() { defaults(); }
        void defaults() { const auto& T = typeInfo (type); for (int k = 0; k < kMaxKnobs; ++k) p[k] = k < T.nKnobs ? T.knobs[k].def : 0.0f; }
    };

    struct Pad
    {
        char name[41] {};
        float vary = 0.3f;
        int n = 0;
        int takes = 0;          // 0: a new take every hit; 1: the same take every hit (seed lock); N: cycles N takes (round robin)
        std::uint32_t seed = 1; // the first take's seed when takes > 0
        int choke = 0;          // 0: none; 1..8: a hit stops the other pads of the group
        Layer L[kLayers];
        // copies at most 40 bytes, never splitting a UTF-8 character
        void setName (const char* s)
        {
            size_t len = 0; const size_t cap = sizeof (name) - 1;
            while (s != nullptr && s[len] != 0 && len < cap) ++len;
            if (s != nullptr && s[len] != 0) while (len > 0 && (((unsigned char) s[len]) & 0xC0) == 0x80) --len;   // cut before a continuation byte
            if (len > 0) std::memcpy (name, s, len);
            name[len] = 0;
        }
    };

    struct Bank { Pad pads[kPads]; };

    // ---------- factory pads ----------
    struct KV { const char* k; float v; };
    struct LayerSpec { int type, mode; std::initializer_list<KV> knobs; float lvl = 0.8f, dly = 0.0f, pitch = 0.0f, spread = 0.1f, send = 0.25f; int move = 0; float az = 0.0f; bool land = false; };

    inline Layer makeLayer (const LayerSpec& s)
    {
        Layer L; L.type = s.type; L.mode = s.mode; L.defaults();
        const auto& T = typeInfo (s.type);
        for (const auto& kv : s.knobs) for (int k = 0; k < T.nKnobs; ++k) if (std::strcmp (T.knobs[k].id, kv.k) == 0) L.p[k] = kv.v;
        L.lvl = s.lvl; L.dly = s.dly; L.pitch = s.pitch; L.spread = s.spread; L.send = s.send; L.move = s.move; L.az = s.az; L.land = s.land;
        return L;
    }

    inline Bank factoryBank()
    {
        Bank b;
        auto pad = [&] (int i, const char* name, float vary, std::initializer_list<LayerSpec> layers)
        {
            Pad& p = b.pads[i]; p.setName (name); p.vary = vary; p.n = 0; p.seed = 0x51ED27u * (unsigned) (i + 1) + 7u;
            for (const auto& s : layers) if (p.n < kLayers) p.L[p.n++] = makeLayer (s);
        };
        // knobs per type: Strike force size hard weight ring bounce rattle crush punch grit; Swing speed length size whistle pass spin ring grit;
        // Brass root swell length blow growl section drop bell grit; Rise length range air pulse tension tone grit
        pad (0, "Sword slash", 0.35f, {
            { tSwing, 0, { { "speed", 0.78f }, { "length", 0.3f }, { "size", 0.4f }, { "whistle", 0.6f }, { "pass", 0.35f }, { "ring", 0.55f }, { "grit", 0.05f } } },
            { tSwing, 4, { { "speed", 0.6f }, { "length", 0.28f }, { "size", 0.35f }, { "pass", 0.3f }, { "ring", 0.5f } }, 0.35f, 0, 0, 0.3f } });
        pad (1, "Sword clash", 0.3f, {
            { tStrike, 0, { { "force", 0.85f }, { "size", 0.22f }, { "hard", 0.97f }, { "weight", 0.3f }, { "ring", 0.6f }, { "bounce", 0.05f }, { "rattle", 0.1f }, { "crush", 0.0f }, { "punch", 0.7f }, { "grit", 0.15f } }, 0.9f, 0, 0, 0.15f, 0.3f },
            { tStrike, 1, { { "force", 0.8f }, { "size", 0.4f }, { "hard", 0.85f }, { "weight", 0.1f }, { "ring", 0.3f }, { "bounce", 0.05f }, { "rattle", 0.4f }, { "crush", 0.1f }, { "punch", 0.5f }, { "grit", 0.2f } }, 0.6f, 0, 0, 0.3f },
            { tSwing, 0, { { "speed", 0.85f }, { "length", 0.12f }, { "size", 0.35f }, { "whistle", 0.5f }, { "ring", 0.7f } }, 0.45f } });
        pad (2, "Staff twirl", 0.3f, {
            { tSwing, 1, { { "speed", 0.6f }, { "length", 0.75f }, { "size", 0.45f }, { "whistle", 0.45f }, { "spin", 0.7f }, { "ring", 0.2f } }, 0.85f, 0, 0, 0.2f, 0.25f, 5 } });
        pad (3, "Chain whip", 0.35f, {
            { tSwing, 2, { { "speed", 0.82f }, { "length", 0.35f }, { "size", 0.4f }, { "whistle", 0.3f }, { "pass", 0.3f }, { "ring", 0.65f } } },
            { tStrike, 1, { { "force", 0.8f }, { "size", 0.25f }, { "hard", 0.95f }, { "weight", 0.2f }, { "ring", 0.35f }, { "bounce", 0.3f }, { "rattle", 0.8f }, { "crush", 0.0f }, { "punch", 0.8f }, { "grit", 0.2f } }, 0.75f, 240 } });
        pad (4, "Arrow flyby", 0.3f, {
            { tSwing, 3, { { "speed", 0.75f }, { "length", 0.5f }, { "size", 0.35f }, { "whistle", 0.6f }, { "pass", 0.85f }, { "spin", 0.3f }, { "ring", 0.4f } }, 0.9f, 0, 0, 0.1f, 0.35f, 1 } });
        pad (5, "Arrow into wood", 0.3f, {
            { tSwing, 3, { { "speed", 0.75f }, { "length", 0.2f }, { "size", 0.35f }, { "whistle", 0.55f }, { "pass", 0.3f }, { "ring", 0.4f } }, 0.55f },
            { tStrike, 2, { { "force", 0.95f }, { "size", 0.45f }, { "hard", 0.97f }, { "weight", 0.05f }, { "ring", 0.45f }, { "bounce", 0.0f }, { "rattle", 0.15f }, { "crush", 0.35f }, { "punch", 0.8f }, { "grit", 0.1f } }, 1.0f, 130 } });
        pad (6, "Axe heavy swing", 0.3f, {
            { tSwing, 5, { { "speed", 0.62f }, { "length", 0.5f }, { "size", 0.6f }, { "whistle", 0.35f }, { "pass", 0.25f }, { "ring", 0.3f }, { "grit", 0.1f } } },
            { tSwing, 4, { { "speed", 0.55f }, { "length", 0.45f }, { "size", 0.6f }, { "pass", 0.2f }, { "ring", 0.4f } }, 0.35f, 0, 0, 0.4f } });
        pad (7, "Body blow", 0.35f, {
            { tSwing, 4, { { "speed", 0.65f }, { "length", 0.12f }, { "size", 0.5f }, { "ring", 0.6f } }, 0.4f },
            { tStrike, 4, { { "force", 0.95f }, { "size", 0.5f }, { "hard", 0.25f }, { "weight", 0.45f }, { "ring", 0.4f }, { "bounce", 0.0f }, { "rattle", 0.1f }, { "crush", 0.25f }, { "punch", 0.9f }, { "grit", 0.25f } }, 1.0f, 70, 0, 0.1f, 0.15f },
            { tStrike, 2, { { "force", 0.6f }, { "size", 0.8f }, { "hard", 0.4f }, { "weight", 0.3f }, { "ring", 0.2f }, { "bounce", 0.0f }, { "rattle", 0.0f }, { "crush", 0.0f }, { "punch", 0.6f }, { "grit", 0.2f } }, 0.45f, 72, -5 } });
        pad (8, "Shield bash", 0.3f, {
            { tStrike, 2, { { "force", 0.95f }, { "size", 0.6f }, { "hard", 0.7f }, { "weight", 0.65f }, { "ring", 0.45f }, { "bounce", 0.15f }, { "rattle", 0.3f }, { "crush", 0.05f }, { "punch", 0.8f }, { "grit", 0.2f } } },
            { tStrike, 1, { { "force", 0.85f }, { "size", 0.55f }, { "hard", 0.85f }, { "weight", 0.6f }, { "ring", 0.4f }, { "bounce", 0.1f }, { "rattle", 0.7f }, { "crush", 0.0f }, { "punch", 0.7f }, { "grit", 0.2f } }, 0.6f, 2, 0, 0.3f } });
        pad (9, "Stone smash", 0.35f, {
            { tStrike, 3, { { "force", 1.0f }, { "size", 0.55f }, { "hard", 0.85f }, { "weight", 0.8f }, { "ring", 0.45f }, { "bounce", 0.1f }, { "rattle", 0.4f }, { "crush", 0.85f }, { "punch", 0.8f }, { "grit", 0.2f } }, 0.9f, 0, 0, 0.3f, 0.35f },
            { tStrike, 3, { { "force", 0.8f }, { "size", 0.9f }, { "hard", 0.6f }, { "weight", 1.0f }, { "ring", 0.4f }, { "crush", 0.1f }, { "punch", 0.4f }, { "grit", 0.2f } }, 0.5f, 3, -3 } });
        pad (10, "Glass shatter", 0.4f, {
            { tStrike, 5, { { "force", 0.9f }, { "size", 0.45f }, { "hard", 0.95f }, { "weight", 0.3f }, { "ring", 0.55f }, { "bounce", 0.0f }, { "rattle", 0.2f }, { "crush", 0.95f }, { "punch", 0.5f }, { "grit", 0.05f } }, 0.9f, 0, 0, 0.5f, 0.3f },
            { tStrike, 3, { { "force", 0.6f }, { "size", 0.3f }, { "hard", 0.9f }, { "weight", 0.3f }, { "ring", 0.3f }, { "crush", 0.0f }, { "punch", 0.6f }, { "grit", 0.1f } }, 0.35f } });
        pad (11, "Trailer hit", 0.2f, {
            { tStrike, 6, { { "force", 1.0f }, { "size", 0.92f }, { "hard", 0.45f }, { "weight", 0.85f }, { "ring", 0.65f }, { "bounce", 0.0f }, { "rattle", 0.2f }, { "crush", 0.0f }, { "punch", 1.0f }, { "grit", 0.3f } }, 1.0f, 0, 0, 0.25f, 0.5f },
            { tStrike, 0, { { "force", 1.0f }, { "size", 0.85f }, { "hard", 0.75f }, { "weight", 0.9f }, { "ring", 0.7f }, { "bounce", 0.0f }, { "rattle", 0.35f }, { "crush", 0.0f }, { "punch", 0.85f }, { "grit", 0.3f } }, 0.6f, 0, 0, 0.4f, 0.5f },
            { tStrike, 3, { { "force", 1.0f }, { "size", 0.95f }, { "hard", 0.6f }, { "weight", 1.0f }, { "ring", 0.4f }, { "crush", 0.3f }, { "punch", 0.9f }, { "grit", 0.25f } }, 0.5f, 0, -2, 0.3f, 0.2f } });
        pad (12, "Braam", 0.15f, {
            { tBrass, 0, { { "root", 0.43f }, { "swell", 0.15f }, { "length", 0.45f }, { "blow", 0.85f }, { "growl", 0.35f }, { "section", 0.8f }, { "drop", 0.0f }, { "bell", 0.55f }, { "grit", 0.3f } }, 0.9f, 0, 0, 0.4f, 0.45f },
            { tStrike, 6, { { "force", 0.9f }, { "size", 0.95f }, { "hard", 0.4f }, { "weight", 0.9f }, { "ring", 0.6f }, { "punch", 0.7f }, { "grit", 0.25f } }, 0.7f, 0, 0, 0.2f, 0.3f } });
        pad (13, "Braam drop", 0.15f, {
            { tBrass, 2, { { "root", 0.5f }, { "swell", 0.15f }, { "length", 0.55f }, { "blow", 0.95f }, { "growl", 0.55f }, { "section", 1.0f }, { "drop", 0.55f }, { "bell", 0.6f }, { "grit", 0.3f } }, 0.9f, 0, 0, 0.5f, 0.5f },
            { tRise, 2, { { "length", 0.45f }, { "range", 0.55f }, { "air", 0.3f }, { "pulse", 0.3f }, { "tension", 0.4f }, { "tone", 0.4f }, { "grit", 0.2f } }, 0.5f, 0, 0, 0.3f, 0.3f } });
        // the hits land on the riser's end (Land on end), whatever its length and the variation make it
        pad (14, "Riser to hit", 0.15f, {
            { tRise, 0, { { "length", 0.38f }, { "range", 0.5f }, { "air", 0.45f }, { "pulse", 0.55f }, { "tension", 0.55f }, { "tone", 0.6f }, { "grit", 0.15f } }, 0.8f, 0, 0, 0.3f, 0.4f, 5 },
            { tStrike, 6, { { "force", 1.0f }, { "size", 0.9f }, { "hard", 0.5f }, { "weight", 0.9f }, { "ring", 0.65f }, { "punch", 0.9f }, { "grit", 0.3f } }, 1.0f, 0, 0, 0.3f, 0.5f, 0, 0.0f, true },
            { tStrike, 0, { { "force", 1.0f }, { "size", 0.85f }, { "hard", 0.75f }, { "weight", 0.9f }, { "ring", 0.65f }, { "rattle", 0.3f }, { "punch", 0.9f }, { "grit", 0.3f } }, 0.55f, 0, 0, 0.3f, 0.5f, 0, 0.0f, true } });
        pad (15, "Suck to boom", 0.2f, {
            { tRise, 3, { { "length", 0.18f }, { "range", 0.5f }, { "air", 0.7f }, { "pulse", 0.0f }, { "tension", 0.5f }, { "tone", 0.7f }, { "grit", 0.15f } }, 0.8f, 0, 0, 0.1f, 0.35f, 4 },
            { tStrike, 6, { { "force", 1.0f }, { "size", 0.97f }, { "hard", 0.45f }, { "weight", 1.0f }, { "ring", 0.7f }, { "rattle", 0.15f }, { "punch", 0.9f }, { "grit", 0.35f } }, 1.0f, 0, 0, 0.35f, 0.45f, 0, 0.0f, true },
            { tRise, 2, { { "length", 0.3f }, { "range", 0.55f }, { "air", 0.25f }, { "pulse", 0.2f }, { "tension", 0.4f }, { "tone", 0.4f }, { "grit", 0.2f } }, 0.55f, 0, 0, 0.3f, 0.3f, 0, 0.0f, true },
            { tBrass, 2, { { "root", 0.4f }, { "swell", 0.0f }, { "length", 0.15f }, { "blow", 0.95f }, { "growl", 0.5f }, { "section", 0.75f }, { "bell", 0.55f }, { "grit", 0.35f } }, 0.5f, 0, 0, 0.5f, 0.4f, 0, 0.0f, true } });
        // level trims (dB) measured offline so the pads sit within about 8 LU at the Forge preset: swings about -17 LUFS,
        // hits -14, the big ones (trailer hit, braams, risers) -12
        static const float trimDb[kPads] = { 7.0f, 2.9f, -2.5f, 1.9f, 9.3f, -3.7f, 6.6f, 11.1f, -3.5f, 1.4f, 5.5f, -4.8f, 0.9f, 3.6f, -5.8f, -3.3f };
        for (int i = 0; i < kPads; ++i)
            for (int l = 0; l < b.pads[i].n; ++l) b.pads[i].L[l].lvl = clampv (b.pads[i].L[l].lvl * std::pow (10.0f, trimDb[i] / 20.0f), 0.0f, 1.5f);
        return b;
    }

    // ---------- Randomize: a new pad from a recipe that holds together (a hit with its whoosh, a riser that lands on a
    // hit, a braam over a drum...), every mode and knob drawn from a range that sounds like something. Grit stays low.
    inline void randomizePad (Rng& r, Pad& p)
    {
        auto rr = [&] (double a, double b) { return (float) (a + (b - a) * r.next()); };
        auto pick = [&] (int n) { return std::min (n - 1, (int) (r.next() * n)); };
        auto strike = [&] (int mode, bool big) {
            Layer L; L.type = tStrike; L.mode = mode; L.defaults();
            const float v[10] = { rr (0.7, 1.0), big ? rr (0.65, 1.0) : rr (0.2, 0.75), mode == 4 ? rr (0.15, 0.45) : rr (0.55, 0.97),
                                  big ? rr (0.6, 1.0) : rr (0.1, 0.8), rr (0.25, 0.8), rr (0.0, 0.3), rr (0.0, 0.6), rr (0.0, mode == 3 || mode == 5 ? 1.0 : 0.4),
                                  rr (0.4, 1.0), rr (0.0, 0.22) };
            for (int k = 0; k < 10; ++k) L.p[k] = v[k];
            L.lvl = rr (0.7, 1.0); L.spread = rr (0.05, 0.4); L.send = rr (0.15, 0.45);
            return L; };
        auto swing = [&] (bool fly) {
            Layer L; L.type = tSwing; L.mode = pick (6); L.defaults();
            const float v[8] = { rr (0.5, 0.9), rr (0.15, 0.6), rr (0.25, 0.7), rr (0.3, 0.7), fly ? rr (0.6, 0.95) : rr (0.1, 0.4),
                                 r.next() < 0.25 ? rr (0.3, 0.8) : 0.0f, rr (0.2, 0.8), rr (0.0, 0.12) };
            for (int k = 0; k < 8; ++k) L.p[k] = v[k];
            L.lvl = rr (0.7, 1.0); L.spread = rr (0.05, 0.3); L.send = rr (0.15, 0.35); L.move = fly ? 1 + pick (2) : 0;
            return L; };
        auto brass = [&] {
            Layer L; L.type = tBrass; L.mode = pick (3); L.defaults();
            const float v[9] = { rr (0.3, 0.55), rr (0.0, 0.5), rr (0.25, 0.6), rr (0.7, 0.95), rr (0.15, 0.6), rr (0.6, 1.0),
                                 r.next() < 0.3 ? rr (0.3, 0.7) : 0.0f, rr (0.4, 0.65), rr (0.05, 0.25) };
            for (int k = 0; k < 9; ++k) L.p[k] = v[k];
            L.lvl = rr (0.8, 1.0); L.spread = rr (0.3, 0.5); L.send = rr (0.3, 0.5);
            return L; };
        auto rise = [&] (int mode) {
            Layer L; L.type = tRise; L.mode = mode; L.defaults();
            const float v[7] = { mode == 3 ? rr (0.12, 0.35) : rr (0.25, 0.6), rr (0.3, 0.8), rr (0.2, 0.7), rr (0.1, 0.6), rr (0.35, 0.7), rr (0.3, 0.8), rr (0.0, 0.2) };
            for (int k = 0; k < 7; ++k) L.p[k] = v[k];
            L.lvl = rr (0.7, 0.9); L.spread = rr (0.1, 0.35); L.send = rr (0.25, 0.45); L.move = r.next() < 0.4 ? 5 : 0;
            return L; };
        static const char* const tail[7] = { "hit", "smash", "impact", "slam", "crash", "blow", "strike" };
        auto mname = [&] (int t, int m) { std::string x = typeInfo (t).modes[m]; for (auto& c : x) if (c >= 'A' && c <= 'Z') c = (char) (c - 'A' + 'a'); return x; };
        Pad n; n.vary = rr (0.2, 0.4); n.takes = 0; n.choke = p.choke; n.seed = (std::uint32_t) (r.next() * 4294967295.0) | 1u;
        std::string name;
        switch (pick (7))
        {
            case 0: {   // a hit, with a second material under it
                const int a = pick (7), b = pick (7);
                n.L[n.n++] = strike (a, false);
                Layer L = strike (b, r.next() < 0.5); L.lvl = rr (0.35, 0.6); L.dly = rr (0.0, 6.0); L.pitch = rr (-5.0, 2.0); n.L[n.n++] = L;
                name = mname (tStrike, a) + (a != b ? " and " + mname (tStrike, b) : "") + " " + tail[pick (7)];
                break; }
            case 1: {   // a whoosh into a hit
                Layer w = swing (false); n.L[n.n++] = w;
                const int a = pick (7); Layer h = strike (a, false); h.dly = rr (60.0, 260.0); n.L[n.n++] = h;
                if (r.next() < 0.5) { Layer b = strike (4, false); b.lvl = rr (0.3, 0.5); b.dly = h.dly + 2.0f; n.L[n.n++] = b; }
                name = mname (tSwing, w.mode) + " into " + mname (tStrike, a); break; }
            case 2: {   // a big stack
                const int a = pick (7);
                n.L[n.n++] = strike (6, true);
                Layer m = strike (a, true); m.lvl = rr (0.5, 0.8); n.L[n.n++] = m;
                if (r.next() < 0.5) { Layer d = strike (3, true); d.lvl = rr (0.3, 0.5); d.pitch = rr (-4.0, 0.0); n.L[n.n++] = d; }
                name = "Big " + mname (tStrike, a) + " " + tail[pick (7)]; break; }
            case 3: {   // a braam over a drum
                Layer b = brass(); n.L[n.n++] = b;
                Layer d = strike (6, true); d.lvl = rr (0.5, 0.8); n.L[n.n++] = d;
                name = mname (tBrass, b.mode) + " braam"; break; }
            case 4: {   // a riser that lands on a hit
                const int m = pick (2) == 0 ? 0 : 1; n.L[n.n++] = rise (m);
                Layer h = strike (6, true); h.land = true; n.L[n.n++] = h;
                const int a = pick (6); Layer h2 = strike (a, true); h2.land = true; h2.lvl = rr (0.4, 0.7); n.L[n.n++] = h2;
                name = mname (tRise, m) + " to " + mname (tStrike, a) + " " + tail[pick (7)]; break; }
            case 5: {   // whooshes
                Layer a = swing (r.next() < 0.4); n.L[n.n++] = a;
                if (r.next() < 0.5) { Layer b = swing (false); b.lvl = rr (0.3, 0.6); n.L[n.n++] = b; }
                name = mname (tSwing, a.mode) + (a.move ? " pass-by" : " whoosh"); break; }
            default: {  // a suck into a boom
                n.L[n.n++] = rise (3);
                Layer h = strike (6, true); h.land = true; n.L[n.n++] = h;
                if (r.next() < 0.5) { Layer d = rise (2); d.land = true; d.lvl = rr (0.4, 0.6); n.L[n.n++] = d; }
                name = "Suck to " + std::string (tail[pick (7)]); break; }
        }
        if (! name.empty() && name[0] >= 'a' && name[0] <= 'z') name[0] = (char) (name[0] - 'a' + 'A');
        n.setName (name.c_str());
        p = n;
    }

    // ---------- the bank as text (saved with the session and in .forged bank files) ----------
    // "forged2;" then one entry per pad, ';' after each: name|vary|layers|takes|seed|choke|layer|layer...
    // layer: type,mode,on,lvl,dly,pitch,az,spread,move,send,solo,land,sync,beats,p0..p9
    // Numbers are written and read here, by hand, so the text is the same in every locale (no printf or atof).
    // "forged1;" (0.1.0: name|vary|layers|layer..., layer: type,mode,on,lvl,dly,pitch,az,spread,move,send,p0..p8) still loads.
    namespace txt
    {
        inline void num (std::string& s, double v, int decimals = 5)
        {
            if (! std::isfinite (v)) v = 0.0;
            if (v < 0.0) { s += '-'; v = -v; }
            double scale = 1.0; for (int i = 0; i < decimals; ++i) scale *= 10.0;
            const unsigned long long q = (unsigned long long) std::llround (std::min (v, 1.0e12) * scale);
            const unsigned long long ip = q / (unsigned long long) scale; unsigned long long fp = q % (unsigned long long) scale;
            s += std::to_string (ip);
            if (fp == 0) return;
            char d[24]; int n = decimals; d[n] = 0;
            for (int i = n - 1; i >= 0; --i) { d[i] = (char) ('0' + (int) (fp % 10)); fp /= 10; }
            while (n > 0 && d[n - 1] == '0') d[--n] = 0;
            s += '.'; s += d;
        }
        // a plain decimal number ([-+]digits[.digits][e[-+]digits]); false for anything else (nan, inf, junk, above 1e10: a seed reaches 4.3e9)
        inline bool parse (const std::string& t, double& out)
        {
            size_t i = 0; const size_t n = t.size();
            while (i < n && (t[i] == ' ' || t[i] == '\t')) ++i;
            bool neg = false; if (i < n && (t[i] == '-' || t[i] == '+')) { neg = t[i] == '-'; ++i; }
            double v = 0.0; int digits = 0;
            while (i < n && t[i] >= '0' && t[i] <= '9') { v = v * 10.0 + (t[i] - '0'); ++i; ++digits; }
            if (i < n && t[i] == '.')
            {
                ++i; double f = 0.1;
                while (i < n && t[i] >= '0' && t[i] <= '9') { v += (t[i] - '0') * f; f *= 0.1; ++i; ++digits; }
            }
            if (digits == 0) return false;
            if (i < n && (t[i] == 'e' || t[i] == 'E'))
            {
                ++i; bool en = false; if (i < n && (t[i] == '-' || t[i] == '+')) { en = t[i] == '-'; ++i; }
                int e = 0, ed = 0; while (i < n && t[i] >= '0' && t[i] <= '9' && e < 400) { e = e * 10 + (t[i] - '0'); ++i; ++ed; }
                if (ed == 0) return false;
                v *= std::pow (10.0, en ? -e : e);
            }
            while (i < n && (t[i] == ' ' || t[i] == '\t' || t[i] == '\r' || t[i] == '\n')) ++i;
            if (i != n || ! std::isfinite (v) || v > 1.0e10) return false;
            out = neg ? -v : v; return true;
        }
        inline std::vector<std::string> split (const std::string& s, char sep)
        {
            std::vector<std::string> f; size_t a = 0;
            while (true) { const size_t e = s.find (sep, a); f.push_back (s.substr (a, e == std::string::npos ? std::string::npos : e - a)); if (e == std::string::npos) break; a = e + 1; }
            return f;
        }
        // a field, or the fallback when it is missing or not a finite number
        inline double get (const std::vector<double>& v, const std::vector<bool>& ok, size_t i, double fallback) { return i < v.size() && ok[i] ? v[i] : fallback; }
    }

    inline std::string bankToText (const Bank& b)
    {
        std::string s = "forged2;";
        for (int i = 0; i < kPads; ++i)
        {
            const Pad& p = b.pads[i];
            for (const char* c = p.name; *c; ++c) s += (*c == '|' || *c == ';' || *c == '\n' || *c == '\r') ? ' ' : *c;
            s += '|'; txt::num (s, p.vary); s += '|'; s += std::to_string (p.n);
            s += '|'; s += std::to_string (p.takes); s += '|'; s += std::to_string ((unsigned long) p.seed); s += '|'; s += std::to_string (p.choke);
            for (int l = 0; l < p.n; ++l)
            {
                const Layer& L = p.L[l];
                s += '|';
                s += std::to_string (L.type); s += ','; s += std::to_string (L.mode); s += ','; s += L.on ? '1' : '0'; s += ',';
                txt::num (s, L.lvl); s += ','; txt::num (s, L.dly, 3); s += ','; txt::num (s, L.pitch); s += ','; txt::num (s, L.az, 3); s += ',';
                txt::num (s, L.spread); s += ','; s += std::to_string (L.move); s += ','; txt::num (s, L.send); s += ',';
                s += L.solo ? '1' : '0'; s += ','; s += L.land ? '1' : '0'; s += ','; s += L.sync ? '1' : '0'; s += ','; txt::num (s, L.beats, 4);
                for (int k = 0; k < kMaxKnobs; ++k) { s += ','; txt::num (s, L.p[k]); }
            }
            s += ';';
        }
        return s;
    }

    // takes "forged2;" (or the older "forged1;"); every number is checked: missing, not finite or out of range falls back to a sane value
    inline bool bankFromText (const std::string& s, Bank& out)
    {
        const bool v2 = s.rfind ("forged2;", 0) == 0, v1 = s.rfind ("forged1;", 0) == 0;
        if (! v1 && ! v2) return false;
        Bank b = factoryBank();
        size_t at = 8;
        for (int i = 0; i < kPads && at < s.size(); ++i)
        {
            const size_t end = s.find (';', at);
            const std::string line = s.substr (at, end == std::string::npos ? std::string::npos : end - at);
            at = end == std::string::npos ? s.size() : end + 1;
            const auto f = txt::split (line, '|');
            if (f.size() < 3) continue;
            const size_t first = v2 ? 6 : 3;
            if (f.size() < first) continue;
            Pad p; p.setName (f[0].c_str());
            double x = 0.0;
            p.vary = txt::parse (f[1], x) ? clampv ((float) x, 0.0f, 1.0f) : 0.3f;
            const int n = txt::parse (f[2], x) ? clampv ((int) x, 0, kLayers) : 0;
            if (v2)
            {
                p.takes = txt::parse (f[3], x) ? clampv ((int) x, 0, kMaxTakes) : 0;
                p.seed = txt::parse (f[4], x) && x >= 0.0 ? (std::uint32_t) std::min (x, 4294967295.0) : 1u;
                p.choke = txt::parse (f[5], x) ? clampv ((int) x, 0, kChokeGroups) : 0;
            }
            p.n = 0;
            for (int l = 0; l < n && first + (size_t) l < f.size(); ++l)
            {
                const auto parts = txt::split (f[first + (size_t) l], ',');
                std::vector<double> v (parts.size(), 0.0); std::vector<bool> ok (parts.size(), false);
                for (size_t q = 0; q < parts.size(); ++q) ok[q] = txt::parse (parts[q], v[q]);
                if (parts.size() < 10 || ! ok[0]) continue;
                Layer L; L.type = clampv ((int) v[0], 0, kNumTypes - 1); L.defaults();
                L.mode = clampv ((int) txt::get (v, ok, 1, 0), 0, typeInfo (L.type).nModes - 1);
                L.on = txt::get (v, ok, 2, 1) > 0.5;
                L.lvl = clampv ((float) txt::get (v, ok, 3, 0.8), 0.0f, 1.5f);
                L.dly = clampv ((float) txt::get (v, ok, 4, 0), 0.0f, kMaxDelayMs);
                L.pitch = clampv ((float) txt::get (v, ok, 5, 0), -24.0f, 24.0f);
                L.az = (float) wrapDeg (txt::get (v, ok, 6, 0));
                L.spread = clampv ((float) txt::get (v, ok, 7, 0.1), 0.0f, 1.0f);
                L.move = clampv ((int) txt::get (v, ok, 8, 0), 0, kNumMoves - 1);
                L.send = clampv ((float) txt::get (v, ok, 9, 0.25), 0.0f, 1.0f);
                size_t k0 = 10;
                if (v2)
                {
                    L.solo = txt::get (v, ok, 10, 0) > 0.5; L.land = txt::get (v, ok, 11, 0) > 0.5; L.sync = txt::get (v, ok, 12, 0) > 0.5;
                    L.beats = clampv ((float) txt::get (v, ok, 13, 0), 0.0f, kMaxBeats);
                    k0 = 14;
                    for (int k = 0; k < kMaxKnobs; ++k) L.p[k] = clampv ((float) txt::get (v, ok, k0 + (size_t) k, L.p[k]), 0.0f, 1.0f);
                }
                else
                {
                    // 0.1.0 had nine knobs; Strike's Punch (knob 8) is new, so its old Grit (knob 8) moves to 9 and Punch is off
                    for (int k = 0; k < 9; ++k) L.p[k] = clampv ((float) txt::get (v, ok, k0 + (size_t) k, L.p[k]), 0.0f, 1.0f);
                    if (L.type == tStrike) { L.p[9] = L.p[8]; L.p[8] = 0.0f; }
                }
                p.L[p.n++] = L;
            }
            b.pads[i] = p;
        }
        out = b;
        return true;
    }
}
