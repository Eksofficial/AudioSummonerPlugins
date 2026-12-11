#pragma once

// Forged: the generator types, their modes and knobs, the pad bank (16 pads of up to 4 layers) and the factory pads.

#include <cstdio>
#include <cstring>
#include <string>
#include "ForgedCore.h"

namespace fgd
{
    enum Type { tStrike = 0, tSwing, tBrass, tRise, kNumTypes };
    constexpr int kMaxKnobs = 9, kLayers = 4, kPads = 16;

    struct Knob { const char* id; const char* name; float def; const char* help; };
    struct TypeInfo { const char* name; int nModes; const char* modes[8]; int nKnobs; Knob knobs[kMaxKnobs]; const char* how; };

    inline const TypeInfo& typeInfo (int t)
    {
        static const TypeInfo T[kNumTypes] = {
            { "Strike", 7, { "Steel", "Armor", "Wood", "Stone", "Body", "Glass", "Drum" }, 9, {
                { "force",  "Force",    0.8f,  "How fast the striker arrives." },
                { "size",   "Size",     0.5f,  "How big the struck object is: lower and heavier as it grows." },
                { "hard",   "Hardness", 0.65f, "How hard the striker is: a soft fist or mallet, up to a steel edge." },
                { "weight", "Weight",   0.5f,  "How heavy the striker is, from a dagger to a falling boulder." },
                { "ring",   "Ring",     0.5f,  "How long the object rings." },
                { "bounce", "Bounce",   0.2f,  "Lets the striker fall back and strike again." },
                { "rattle", "Rattle",   0.25f, "Loose parts that rattle against the object." },
                { "crush",  "Crush",    0.2f,  "How easily the object cracks, splinters or shatters." },
                { "grit",   "Grit",     0.2f,  "Saturation on the layer." } },
              "Two objects collide: a striker with its own mass, speed and hardness meets a body with dozens of resonances. The contact force is solved every sample, so harder and faster hits come out brighter, loose parts rattle against the body, and brittle objects crack and throw debris that bounces." },
            { "Swing", 6, { "Blade", "Staff", "Chain", "Arrow", "Cloth", "Heavy" }, 8, {
                { "speed",   "Speed",   0.65f, "How fast the object moves through the air." },
                { "length",  "Length",  0.4f,  "How long the swing lasts." },
                { "size",    "Size",    0.45f, "How thick and long the object is: thicker means lower." },
                { "whistle", "Whistle", 0.5f,  "How clean and tonal the vortex whistle is, against rough wake noise." },
                { "pass",    "Pass-by", 0.2f,  "How close it passes your ear, with the Doppler shift that brings." },
                { "spin",    "Spin",    0.0f,  "0 is one arc. Turn it up for a continuous spin." },
                { "ring",    "Ring",    0.35f, "How much the air rattles the object itself: blade ring, chain links, flapping cloth." },
                { "grit",    "Grit",    0.1f,  "Saturation on the layer." } },
              "Air flowing past the object sheds vortices: each part along its length whistles at a pitch set by its speed and thickness, with a turbulent wake behind it. The swing's path sets the speed of every part, the sound passes your ear with a real Doppler shift, and the turbulence shakes the object itself." },
            { "Brass", 3, { "Low brass", "Horns", "Machine" }, 9, {
                { "root",    "Root",    0.43f, "The section's lowest note." },
                { "swell",   "Swell",   0.2f,  "How slowly the section swells in." },
                { "length",  "Length",  0.4f,  "How long the note is held." },
                { "blow",    "Blow",    0.75f, "How hard the players blow: louder and brassier, up to the cracking blare of fortissimo." },
                { "growl",   "Growl",   0.3f,  "The players growl into their instruments." },
                { "section", "Section", 0.75f, "How many players, spread over octaves and a fifth." },
                { "drop",    "Drop",    0.0f,  "The section falls off the note at the end." },
                { "bell",    "Bell",    0.5f,  "How bright the bells are." },
                { "grit",    "Grit",    0.3f,  "Saturation on the layer." } },
              "A brass section built from physical models: each player's lips buzz against the air in a tube, the tube's resonance picks the note, and loud playing steepens the sound wave inside the bore until it blares. Machine plays the section into a resonant steel tank." },
            { "Rise", 4, { "Bowed", "Spin-up", "Spin-down", "Suck" }, 7, {
                { "length",  "Length",  0.4f,  "How long the rise lasts." },
                { "range",   "Range",   0.5f,  "How far it climbs or falls." },
                { "air",     "Air",     0.5f,  "How much rushing air is in it." },
                { "pulse",   "Pulse",   0.35f, "Bow strokes or rotor blades: how fast it pulses." },
                { "tension", "Tension", 0.5f,  "How late the rise saves its push." },
                { "tone",    "Tone",    0.55f, "How bright it gets." },
                { "grit",    "Grit",    0.2f,  "Saturation on the layer." } },
              "Bowed: a bow drawn harder and faster across a metal plate until it screams. Spin-up and Spin-down: a rotor spinning up or winding down inside a ringing steel casing. Suck: air drawn faster and faster through a pipe, stopped dead at the end." },
        };
        return T[clampv (t, 0, kNumTypes - 1)];
    }

    struct Layer
    {
        int type = tStrike, mode = 0;
        bool on = true;
        float lvl = 0.8f, dly = 0.0f, pitch = 0.0f, az = 0.0f, spread = 0.1f;
        int move = 0;
        float send = 0.25f;
        float p[kMaxKnobs] {};
        void defaults() { const auto& T = typeInfo (type); for (int k = 0; k < kMaxKnobs; ++k) p[k] = k < T.nKnobs ? T.knobs[k].def : 0.0f; }
    };

    struct Pad
    {
        char name[41] {};
        float vary = 0.3f;
        int n = 0;
        Layer L[kLayers];
        void setName (const char* s) { std::snprintf (name, sizeof (name), "%s", s); }
    };

    struct Bank { Pad pads[kPads]; };

    // ---------- factory pads ----------
    struct KV { const char* k; float v; };
    struct LayerSpec { int type, mode; std::initializer_list<KV> knobs; float lvl = 0.8f, dly = 0.0f, pitch = 0.0f, spread = 0.1f, send = 0.25f; int move = 0; float az = 0.0f; };

    inline Layer makeLayer (const LayerSpec& s)
    {
        Layer L; L.type = s.type; L.mode = s.mode; L.defaults();
        const auto& T = typeInfo (s.type);
        for (const auto& kv : s.knobs) for (int k = 0; k < T.nKnobs; ++k) if (std::strcmp (T.knobs[k].id, kv.k) == 0) L.p[k] = kv.v;
        L.lvl = s.lvl; L.dly = s.dly; L.pitch = s.pitch; L.spread = s.spread; L.send = s.send; L.move = s.move; L.az = s.az;
        return L;
    }

    inline Bank factoryBank()
    {
        Bank b;
        auto pad = [&] (int i, const char* name, float vary, std::initializer_list<LayerSpec> layers)
        {
            Pad& p = b.pads[i]; p.setName (name); p.vary = vary; p.n = 0;
            for (const auto& s : layers) if (p.n < kLayers) p.L[p.n++] = makeLayer (s);
        };
        // knobs per type: Strike force size hard weight ring bounce rattle crush grit; Swing speed length size whistle pass spin ring grit;
        // Brass root swell length blow growl section drop bell grit; Rise length range air pulse tension tone grit
        pad (0, "Sword slash", 0.35f, {
            { tSwing, 0, { { "speed", 0.78f }, { "length", 0.3f }, { "size", 0.4f }, { "whistle", 0.6f }, { "pass", 0.35f }, { "ring", 0.55f }, { "grit", 0.05f } } },
            { tSwing, 4, { { "speed", 0.6f }, { "length", 0.28f }, { "size", 0.35f }, { "pass", 0.3f }, { "ring", 0.5f } }, 0.35f, 0, 0, 0.3f } });
        pad (1, "Sword clash", 0.3f, {
            { tStrike, 0, { { "force", 0.85f }, { "size", 0.22f }, { "hard", 0.97f }, { "weight", 0.3f }, { "ring", 0.6f }, { "bounce", 0.05f }, { "rattle", 0.1f }, { "crush", 0.0f }, { "grit", 0.15f } }, 0.9f, 0, 0, 0.15f, 0.3f },
            { tSwing, 0, { { "speed", 0.85f }, { "length", 0.12f }, { "size", 0.35f }, { "whistle", 0.5f }, { "ring", 0.7f } }, 0.45f } });
        pad (2, "Staff twirl", 0.3f, {
            { tSwing, 1, { { "speed", 0.6f }, { "length", 0.75f }, { "size", 0.45f }, { "whistle", 0.45f }, { "spin", 0.7f }, { "ring", 0.2f } }, 0.85f, 0, 0, 0.2f, 0.25f, 5 } });
        pad (3, "Chain whip", 0.35f, {
            { tSwing, 2, { { "speed", 0.82f }, { "length", 0.35f }, { "size", 0.4f }, { "whistle", 0.3f }, { "pass", 0.3f }, { "ring", 0.65f } } },
            { tStrike, 1, { { "force", 0.8f }, { "size", 0.25f }, { "hard", 0.95f }, { "weight", 0.2f }, { "ring", 0.35f }, { "bounce", 0.3f }, { "rattle", 0.8f }, { "crush", 0.0f }, { "grit", 0.2f } }, 0.75f, 240 } });
        pad (4, "Arrow flyby", 0.3f, {
            { tSwing, 3, { { "speed", 0.75f }, { "length", 0.5f }, { "size", 0.35f }, { "whistle", 0.6f }, { "pass", 0.85f }, { "ring", 0.4f } }, 0.9f, 0, 0, 0.1f, 0.35f, 1 } });
        pad (5, "Arrow into wood", 0.3f, {
            { tSwing, 3, { { "speed", 0.75f }, { "length", 0.2f }, { "size", 0.35f }, { "whistle", 0.55f }, { "pass", 0.3f }, { "ring", 0.4f } }, 0.55f },
            { tStrike, 2, { { "force", 0.95f }, { "size", 0.45f }, { "hard", 0.97f }, { "weight", 0.05f }, { "ring", 0.45f }, { "bounce", 0.0f }, { "rattle", 0.15f }, { "crush", 0.35f }, { "grit", 0.1f } }, 1.0f, 130 } });
        pad (6, "Axe heavy swing", 0.3f, {
            { tSwing, 5, { { "speed", 0.62f }, { "length", 0.5f }, { "size", 0.6f }, { "whistle", 0.35f }, { "pass", 0.25f }, { "ring", 0.3f }, { "grit", 0.1f } } },
            { tSwing, 4, { { "speed", 0.55f }, { "length", 0.45f }, { "size", 0.6f }, { "pass", 0.2f }, { "ring", 0.4f } }, 0.35f, 0, 0, 0.4f } });
        pad (7, "Body blow", 0.35f, {
            { tSwing, 4, { { "speed", 0.65f }, { "length", 0.12f }, { "size", 0.5f }, { "ring", 0.6f } }, 0.4f },
            { tStrike, 4, { { "force", 0.95f }, { "size", 0.5f }, { "hard", 0.25f }, { "weight", 0.45f }, { "ring", 0.4f }, { "bounce", 0.0f }, { "rattle", 0.1f }, { "crush", 0.25f }, { "grit", 0.25f } }, 1.0f, 70, 0, 0.1f, 0.15f } });
        pad (8, "Shield bash", 0.3f, {
            { tStrike, 2, { { "force", 0.95f }, { "size", 0.6f }, { "hard", 0.7f }, { "weight", 0.65f }, { "ring", 0.45f }, { "bounce", 0.15f }, { "rattle", 0.3f }, { "crush", 0.05f }, { "grit", 0.2f } } },
            { tStrike, 1, { { "force", 0.85f }, { "size", 0.55f }, { "hard", 0.85f }, { "weight", 0.6f }, { "ring", 0.4f }, { "bounce", 0.1f }, { "rattle", 0.7f }, { "crush", 0.0f }, { "grit", 0.2f } }, 0.6f, 2, 0, 0.3f } });
        pad (9, "Stone smash", 0.35f, {
            { tStrike, 3, { { "force", 1.0f }, { "size", 0.55f }, { "hard", 0.85f }, { "weight", 0.8f }, { "ring", 0.45f }, { "bounce", 0.1f }, { "rattle", 0.4f }, { "crush", 0.85f }, { "grit", 0.2f } }, 0.9f, 0, 0, 0.3f, 0.35f },
            { tStrike, 3, { { "force", 0.8f }, { "size", 0.9f }, { "hard", 0.6f }, { "weight", 1.0f }, { "ring", 0.4f }, { "crush", 0.1f }, { "grit", 0.2f } }, 0.5f, 3, -3 } });
        pad (10, "Glass shatter", 0.4f, {
            { tStrike, 5, { { "force", 0.9f }, { "size", 0.45f }, { "hard", 0.95f }, { "weight", 0.3f }, { "ring", 0.55f }, { "bounce", 0.0f }, { "rattle", 0.2f }, { "crush", 0.95f }, { "grit", 0.05f } }, 0.9f, 0, 0, 0.5f, 0.3f },
            { tStrike, 3, { { "force", 0.6f }, { "size", 0.3f }, { "hard", 0.9f }, { "weight", 0.3f }, { "ring", 0.3f }, { "crush", 0.0f }, { "grit", 0.1f } }, 0.35f } });
        pad (11, "Trailer hit", 0.2f, {
            { tStrike, 6, { { "force", 1.0f }, { "size", 0.92f }, { "hard", 0.45f }, { "weight", 0.85f }, { "ring", 0.65f }, { "bounce", 0.0f }, { "rattle", 0.2f }, { "crush", 0.0f }, { "grit", 0.3f } }, 1.0f, 0, 0, 0.25f, 0.5f },
            { tStrike, 0, { { "force", 1.0f }, { "size", 0.85f }, { "hard", 0.75f }, { "weight", 0.9f }, { "ring", 0.7f }, { "bounce", 0.0f }, { "rattle", 0.35f }, { "crush", 0.0f }, { "grit", 0.3f } }, 0.6f, 0, 0, 0.4f, 0.5f },
            { tStrike, 3, { { "force", 1.0f }, { "size", 0.95f }, { "hard", 0.6f }, { "weight", 1.0f }, { "ring", 0.4f }, { "crush", 0.3f }, { "grit", 0.25f } }, 0.5f, 0, -2, 0.3f, 0.2f } });
        pad (12, "Braam", 0.15f, {
            { tBrass, 0, { { "root", 0.43f }, { "swell", 0.15f }, { "length", 0.45f }, { "blow", 0.85f }, { "growl", 0.35f }, { "section", 0.8f }, { "drop", 0.0f }, { "bell", 0.55f }, { "grit", 0.3f } }, 0.9f, 0, 0, 0.4f, 0.45f },
            { tStrike, 6, { { "force", 0.9f }, { "size", 0.95f }, { "hard", 0.4f }, { "weight", 0.9f }, { "ring", 0.6f }, { "grit", 0.25f } }, 0.7f, 0, 0, 0.2f, 0.3f } });
        pad (13, "Braam drop", 0.15f, {
            { tBrass, 2, { { "root", 0.5f }, { "swell", 0.15f }, { "length", 0.55f }, { "blow", 0.95f }, { "growl", 0.55f }, { "section", 1.0f }, { "drop", 0.55f }, { "bell", 0.6f }, { "grit", 0.4f } }, 0.9f, 0, 0, 0.5f, 0.5f },
            { tRise, 2, { { "length", 0.45f }, { "range", 0.55f }, { "air", 0.3f }, { "pulse", 0.3f }, { "tension", 0.4f }, { "tone", 0.4f }, { "grit", 0.2f } }, 0.5f, 0, 0, 0.3f, 0.3f } });
        pad (14, "Riser to hit", 0.15f, {
            { tRise, 0, { { "length", 0.38f }, { "range", 0.5f }, { "air", 0.45f }, { "pulse", 0.55f }, { "tension", 0.55f }, { "tone", 0.6f }, { "grit", 0.15f } }, 0.8f, 0, 0, 0.3f, 0.4f, 5 },
            { tStrike, 6, { { "force", 1.0f }, { "size", 0.9f }, { "hard", 0.5f }, { "weight", 0.9f }, { "ring", 0.65f }, { "grit", 0.3f } }, 1.0f, 2800, 0, 0.3f, 0.5f },
            { tStrike, 0, { { "force", 1.0f }, { "size", 0.85f }, { "hard", 0.75f }, { "weight", 0.9f }, { "ring", 0.65f }, { "rattle", 0.3f }, { "grit", 0.3f } }, 0.55f, 2800, 0, 0.3f, 0.5f } });
        pad (15, "Suck to boom", 0.2f, {
            { tRise, 3, { { "length", 0.18f }, { "range", 0.5f }, { "air", 0.7f }, { "pulse", 0.0f }, { "tension", 0.5f }, { "tone", 0.7f }, { "grit", 0.15f } }, 0.8f, 0, 0, 0.1f, 0.35f, 4 },
            { tStrike, 6, { { "force", 1.0f }, { "size", 0.97f }, { "hard", 0.45f }, { "weight", 1.0f }, { "ring", 0.7f }, { "rattle", 0.15f }, { "grit", 0.35f } }, 1.0f, 1250, 0, 0.35f, 0.45f },
            { tRise, 2, { { "length", 0.3f }, { "range", 0.55f }, { "air", 0.25f }, { "pulse", 0.2f }, { "tension", 0.4f }, { "tone", 0.4f }, { "grit", 0.2f } }, 0.55f, 1250, 0, 0.3f, 0.3f },
            { tBrass, 2, { { "root", 0.4f }, { "swell", 0.0f }, { "length", 0.15f }, { "blow", 0.95f }, { "growl", 0.5f }, { "section", 0.75f }, { "bell", 0.55f }, { "grit", 0.35f } }, 0.5f, 1250, 0, 0.5f, 0.4f } });
        return b;
    }

    // ---------- the bank as text (saved with the session): "forged1;" then one line per pad ----------
    // pad: name|vary|layers, layer: type,mode,on,lvl,dly,pitch,az,spread,move,send,p0..p8 (separated by ':')
    inline std::string bankToText (const Bank& b)
    {
        std::string s = "forged1;";
        char buf[64];
        for (int i = 0; i < kPads; ++i)
        {
            const Pad& p = b.pads[i];
            std::string nm;
            for (const char* c = p.name; *c; ++c) nm += (*c == '|' || *c == ';' || *c == '\n') ? ' ' : *c;
            s += nm; s += '|';
            std::snprintf (buf, sizeof (buf), "%.4g|%d", p.vary, p.n); s += buf;
            for (int l = 0; l < p.n; ++l)
            {
                const Layer& L = p.L[l];
                std::snprintf (buf, sizeof (buf), "|%d,%d,%d,%.4g,%.5g,%.4g,%.4g,%.4g,%d,%.4g", L.type, L.mode, L.on ? 1 : 0, L.lvl, L.dly, L.pitch, L.az, L.spread, L.move, L.send);
                s += buf;
                for (int k = 0; k < kMaxKnobs; ++k) { std::snprintf (buf, sizeof (buf), ",%.4g", L.p[k]); s += buf; }
            }
            s += ';';
        }
        return s;
    }

    inline bool bankFromText (const std::string& s, Bank& out)
    {
        if (s.rfind ("forged1;", 0) != 0) return false;
        Bank b = factoryBank();
        size_t at = 8;
        for (int i = 0; i < kPads && at < s.size(); ++i)
        {
            const size_t end = s.find (';', at);
            const std::string line = s.substr (at, end == std::string::npos ? std::string::npos : end - at);
            at = end == std::string::npos ? s.size() : end + 1;
            // split by '|'
            std::vector<std::string> f; size_t a = 0;
            while (true) { const size_t e = line.find ('|', a); f.push_back (line.substr (a, e == std::string::npos ? std::string::npos : e - a)); if (e == std::string::npos) break; a = e + 1; }
            if (f.size() < 3) continue;
            Pad p; p.setName (f[0].c_str());
            p.vary = clampv ((float) std::atof (f[1].c_str()), 0.0f, 1.0f);
            const int n = clampv (std::atoi (f[2].c_str()), 0, kLayers);
            p.n = 0;
            for (int l = 0; l < n && (size_t) (3 + l) < f.size(); ++l)
            {
                double v[20] {}; int nv = 0; size_t c = 0; const std::string& ls = f[3 + (size_t) l];
                while (nv < 20) { const size_t e = ls.find (',', c); v[nv++] = std::atof (ls.substr (c, e == std::string::npos ? std::string::npos : e - c).c_str()); if (e == std::string::npos) break; c = e + 1; }
                if (nv < 10) continue;
                Layer L; L.type = clampv ((int) v[0], 0, kNumTypes - 1); L.defaults();
                L.mode = clampv ((int) v[1], 0, typeInfo (L.type).nModes - 1); L.on = v[2] > 0.5;
                L.lvl = clampv ((float) v[3], 0.0f, 1.5f); L.dly = clampv ((float) v[4], 0.0f, 8000.0f); L.pitch = clampv ((float) v[5], -24.0f, 24.0f);
                L.az = (float) wrapDeg (v[6]); L.spread = clampv ((float) v[7], 0.0f, 1.0f); L.move = clampv ((int) v[8], 0, kNumMoves - 1); L.send = clampv ((float) v[9], 0.0f, 1.0f);
                for (int k = 0; k < kMaxKnobs && 10 + k < nv; ++k) L.p[k] = clampv ((float) v[10 + k], 0.0f, 1.0f);
                p.L[p.n++] = L;
            }
            b.pads[i] = p;
        }
        out = b;
        return true;
    }
}
