#pragma once
// Cabal's front: six instruments (Impact, Whoosh, Creature, Machine, Magic, World), each one sound made of four parts. A part plays any
// of Cabal's source presets, any preset of five of the suite's instruments (Testudo, Caltrop, Palisade, Springald, Deadfall) or a WAV
// file, through any one of Cabal's effects. Plain C++ (no JUCE). A sound is rendered whole, then played back; Machine and World loop.
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>
#include "CabalVary.h"
#include "CabalModules.h"
#include "TestudoRender.h"
#include "CaltropRender.h"
#include "PalisadeRender.h"
#include "SpringaldRender.h"
#include "DeadfallRender.h"

namespace cnc::impact
{
    constexpr int kParts = 4, kBig = 6, kInstruments = 6, kBins = 600;
    enum Instrument { iImpact, iWhoosh, iCreature, iMachine, iMagic, iWorld };

    namespace dsp { using Wave = std::vector<float>; }      // interleaved stereo

    // ---------- the sources. An id is "c:<engine>:<preset>", "m:<instrument>:<preset>", "s:Palisade:<preset>" (its falling stones) or "file"
    constexpr int kEngineSources = 13, kMachines = 6;
    inline const char* const kMachineName[kMachines] = { "Testudo", "Caltrop", "Palisade", "Palisade stones", "Springald", "Deadfall" };
    inline const std::vector<std::string>& machinePresets (int m)
    {
        static const std::array<std::vector<std::string>, kMachines> all = []
        {
            std::array<std::vector<std::string>, kMachines> a; const auto take = [&a] (int i, const std::vector<sk::Preset>& l) { for (const auto& p : l) a[(size_t) i].push_back (p.name); };
            take (0, tst::presets()); take (1, clt::presets()); take (2, pal::presets()); take (3, pal::presets()); take (4, spr::presets()); take (5, dfl::presets()); return a;
        }();
        return all[(size_t) std::clamp (m, 0, kMachines - 1)];
    }
    // a source as two numbers: group 0..12 a Cabal engine, 13..18 a machine; item its preset. group -1: the file
    struct Ref { int group = -1, item = 0; };
    inline std::string idOf (Ref r)
    {
        if (r.group < 0) return "file";
        if (r.group < kEngineSources) return std::string ("c:") + kEngineName[r.group] + ":" + modules::source (r.group, r.item).name;
        const int m = r.group - kEngineSources; return std::string (m == 3 ? "s:Palisade:" : "m:") + (m == 3 ? std::string() : std::string (kMachineName[m]) + ":") + machinePresets (m)[(size_t) r.item];
    }
    inline Ref refOf (const std::string& id)
    {
        if (id.size() < 3 || id == "file") return { -1, 0 };
        const auto a = id.find (':'), b = id.find (':', a + 1); if (b == std::string::npos) return { -1, 0 };
        const std::string kind = id.substr (0, a), who = id.substr (a + 1, b - a - 1), name = id.substr (b + 1);
        if (kind == "c") { for (int e = 0; e < kEngineSources; ++e) if (who == kEngineName[e]) for (int k = 0; k < modules::kEach; ++k) if (name == modules::source (e, k).name) return { e, k }; return { 0, 0 }; }
        for (int m = 0; m < kMachines; ++m)
        {
            if (kind == "s" ? m != 3 : (who != kMachineName[m])) continue;
            const auto& l = machinePresets (m); for (size_t i = 0; i < l.size(); ++i) if (l[i] == name) return { kEngineSources + m, (int) i };
            return { kEngineSources + m, 0 };
        }
        return { 0, 0 };
    }
    inline int itemsIn (int group) { return group < kEngineSources ? modules::kEach : (int) machinePresets (group - kEngineSources).size(); }
    inline std::string groupName (int group) { return group < 0 ? "Your file" : group < kEngineSources ? kEngineName[group] : kMachineName[group - kEngineSources]; }
    inline std::string itemName (Ref r) { return r.group < kEngineSources ? modules::source (r.group, r.item).name : machinePresets (r.group - kEngineSources)[(size_t) r.item]; }

    constexpr int kEffects = 10;
    inline const char* const kEffectName[kEffects] = { "Drive", "Chorus", "Transient", "EQ", "Compressor", "Tape stop", "Delay", "Grain", "Afterimage", "Reverb" };

    // ---------- the instruments
    struct Def { const char* name; const char* part[kParts]; const char* job[kParts]; const char* knob[kParts]; const char* big[kBig]; };
    inline const Def kDef[kInstruments] = {
        { "Impact", { "Crack", "Body", "Boom", "Debris" }, { "The first instant", "What was struck", "The weight under it", "What falls after" }, { "Edge", "Ring", "Depth", "Amount" },
          { "Size", "Hardness", "Weight", "Brutality", "Scatter", "Tail" } },
        { "Whoosh", { "Air", "Object", "Tone", "Wake" }, { "The rush of it", "What is moving", "What it hums", "What it leaves" }, { "Colour", "Pitch", "Pitch", "Amount" },
          { "Speed", "Size", "Closeness", "Doppler", "Turbulence", "Tail" } },
        { "Creature", { "Voice", "Throat", "Chest", "Breath" }, { "What it cries with", "The shape of its mouth", "How big it is", "Between the cries" }, { "Pitch", "Open", "Depth", "Wet" },
          { "Size", "Anger", "Pitch", "Mouth", "Wetness", "Length" } },
        { "Machine", { "Motor", "Teeth", "Strain", "Rattle" }, { "What drives it", "The regular clicks", "Metal under load", "What has come loose" }, { "Revs", "Rate", "Groan", "Amount" },
          { "Speed", "Size", "Load", "Wear", "Looseness", "Rhythm" } },
        { "Magic", { "Charge", "Release", "Aura", "Sparkle" }, { "The gathering", "The moment it goes", "What hangs in the air", "What it scatters" }, { "Rise", "Snap", "Air", "Amount" },
          { "Power", "Purity", "Charge", "Sparkle", "Darkness", "Tail" } },
        { "World", { "Bed", "Weather", "Near", "Far" }, { "What never stops", "What comes and goes", "Small things close by", "Big things far off" }, { "Colour", "Gusts", "Often", "Often" },
          { "Space", "Density", "Weather", "Life", "Unease", "Length" } } };

    // ---------- presets
    struct PresetPart { const char* source; float semi, db; };
    struct Preset { const char* name; std::uint32_t seed; float secs; PresetPart part[kParts]; float roomSecs, roomDb; };
    inline const std::vector<Preset>& presets (int instrument)
    {
        static const std::vector<Preset> all[kInstruments] = {
          { { "Stone Slam",   1, 3.4f, { { "m:Testudo:Roof clap", -2, -4 },    { "m:Springald:Saw pit", -5, -2 },       { "m:Deadfall:Let it fall", 0, 0 },    { "s:Palisade:Marble stairs", -3, -12 } },  1.6f, -20 },
            { "Metal Crush",  2, 3.2f, { { "m:Caltrop:Six irons", -7, -5 },    { "m:Palisade:Forge row", -12, -1 },     { "m:Deadfall:Switchyard", 0, -1 },    { "s:Palisade:Rust chimes", -5, -13 } },    1.9f, -19 },
            { "Timber Break", 3, 2.6f, { { "m:Palisade:Dry sticks", -3, -1 },  { "m:Springald:Broken stairs", -4, -1 }, { "m:Deadfall:Torn in two", 0, -4 },   { "s:Palisade:Dry sticks", -5, -9 } },      0.9f, -21 },
            { "Deep Drop",    4, 4.6f, { { "m:Testudo:Shield clap", -7, -8 },  { "m:Deadfall:Drowned bell", -5, -5 },   { "m:Deadfall:The gate falls", -3, 0 },{ "s:Palisade:Marble stairs", -10, -17 } }, 3.4f, -15 },
            { "Giant Stomp",  5, 3.2f, { { "m:Testudo:Whole legion", -9, -5 }, { "m:Springald:Ripping chain", -7, -3 }, { "m:Deadfall:Fault line", -2, 0 },    { "s:Palisade:Forge row", -9, -14 } },      1.5f, -20 },
            { "War Blast",    6, 4.0f, { { "m:Testudo:Tight clap", -4, -3 },   { "m:Springald:Torn sail", -12, 0 },     { "m:Deadfall:Let it fall", -5, -1 },  { "s:Palisade:Dry sticks", -12, -10 } },    2.8f, -13 } },
          { { "Blade Past the Ear", 11, 1.2f, { { "c:Noise:Soft Air", 0, -2 },     { "c:Iron:Sword Glass", 0, -8 },        { "c:Strings:Wire Scream", 0, -12 }, { "c:Dust:Shimmer Motes", 0, -14 } }, 1.0f, -20 },
            { "Heavy Swing",        12, 1.6f, { { "c:Noise:Brown Rumble", 0, -1 }, { "c:Legion:Scrap Smash", -7, -8 },     { "c:Flame:Doom Sub", -5, -6 },      { "c:Legion:Earth Rumble", 0, -10 } },  1.4f, -18 },
            { "Arrow Flight",       13, 0.8f, { { "c:Breath:Cave Wind", 7, -3 },   { "m:Caltrop:Six irons", 5, -10 },      { "c:Breath:Bone Whistle", 0, -12 }, { "c:Noise:Bright Fizz", 0, -14 } },  0.8f, -22 },
            { "Spell Rush",         14, 2.0f, { { "c:Noise:Solar Wind", 0, -4 },   { "c:Choir:Ghost Sigh", 0, -6 },        { "c:Codex:Sync Siren", -5, -14 },   { "c:Dust:Reverse Inhale", 0, -8 } },   2.6f, -14 },
            { "Chain Whip",         15, 1.0f, { { "c:Noise:Soft Air", 3, -5 },     { "m:Springald:Ripping chain", 0, -3 }, { "c:Strings:Buzz Sitar", 0, -12 },  { "m:Springald:Torn sail", 0, -10 } },  1.0f, -20 },
            { "Dragon Wing",        16, 2.2f, { { "c:Noise:Brown Rumble", -3, 0 }, { "c:Breath:Beast Growl", -12, -8 },    { "c:Idol:Reese Wall", -12, -10 },   { "c:Dust:Swarm", -5, -14 } },          2.2f, -16 } },
          { { "Cellar Hound", 21, 3.2f, { { "c:Legion:FM Monster", 0, -3 },   { "c:Choir:Demon Voice", -5, -4 },  { "c:Breath:Beast Growl", -12, -5 }, { "c:Breath:Cave Wind", 0, -14 } },  1.2f, -20 },
            { "Deep Troll",   22, 3.6f, { { "c:Breath:Deep Horn", -5, -2 },   { "c:Choir:Abyss Monks", -7, -4 },  { "c:Idol:Reese Wall", -17, -8 },    { "c:Noise:Brown Rumble", 0, -14 } }, 2.0f, -17 },
            { "Imp",          23, 1.8f, { { "c:Legion:Abyss Talker", 9, -3 }, { "c:Choir:Shout", 7, -6 },         { "c:Flame:Static Demon", 0, -14 },  { "c:Noise:Soft Air", 0, -16 } },     0.8f, -22 },
            { "Bone Bird",    24, 2.4f, { { "c:Breath:Shrieker", 5, -3 },     { "c:Choir:Tongue Morph", 5, -6 },  { "c:Strings:Cursed Cello", 0, -10 },{ "c:Noise:Soft Air", 5, -16 } },     1.6f, -18 },
            { "Swamp Thing",  25, 3.4f, { { "c:Legion:Abyss Talker", -7, -3 },{ "c:Choir:Ghost Sigh", -10, -5 },  { "c:Flame:Molten Drone", -12, -8 }, { "c:Dust:Gravel Spill", 0, -12 } },  1.4f, -19 },
            { "War Beast",    26, 4.0f, { { "c:Flame:Hell Bass", 0, -4 },     { "c:Choir:War Chant", -12, -3 },   { "c:Codex:Torn Growl", -12, -6 },   { "c:Noise:Dead Channel", 0, -18 } }, 2.4f, -16 } },
          { { "Rusted Winch",  31, 4.0f, { { "c:Idol:Reese Wall", -12, -8 },     { "m:Caltrop:Six irons", -5, -6 },     { "c:Strings:Cursed Cello", -7, -8 },    { "c:Geiger:Geiger Debris", -5, -14 } }, 0.9f, -22 },
            { "Steam Engine",  32, 4.5f, { { "c:Noise:Brown Rumble", 0, -4 },    { "m:Testudo:Tight clap", -9, -4 },    { "c:Breath:Bass Reed", -12, -10 },      { "m:Palisade:Dry sticks", -5, -14 } },  1.4f, -18 },
            { "Clockwork",     33, 3.5f, { { "c:Codex:Deep Table Sub", 0, -14 }, { "c:Geiger:Tick Trail", 0, -2 },      { "c:Strings:Gut Lute", -5, -12 },       { "c:Iron:UI Tap", 5, -10 } },           0.6f, -24 },
            { "Siege Lift",    34, 5.0f, { { "c:Flame:Molten Drone", -12, -8 },  { "m:Springald:Saw pit", -7, -3 },     { "m:Springald:Ripping chain", -9, -6 }, { "c:Legion:Scrap Smash", -9, -12 } },   1.8f, -17 },
            { "Broken Servo",  35, 3.0f, { { "c:Codex:FM Fang", -12, -8 },       { "c:Geiger:Old Army Meter", -5, -5 }, { "c:Codex:Sync Siren", -12, -12 },      { "c:Dust:Stutter Teeth", 0, -12 } },    0.6f, -24 },
            { "Grinding Mill", 36, 5.0f, { { "c:Noise:Worn Cassette", -7, -6 },  { "c:Iron:Coffin Wood", -12, -4 },     { "c:Legion:Water Rods Bowed", -12, -8 },{ "c:Dust:Gravel Spill", -5, -10 } },    1.2f, -20 } },
          { { "Frost Ward",  41, 3.2f, { { "c:Dust:Reverse Inhale", 5, -8 },   { "c:Codex:Glass Chime Keys", 7, -3 }, { "c:Choir:Valkyrie", 0, -8 },     { "c:Legion:Fairy Glitter", 12, -10 } }, 2.6f, -13 },
            { "Fire Bolt",   42, 2.4f, { { "c:Noise:Campfire", 0, -6 },        { "c:Flame:Impact Clang", -5, -3 },    { "c:Flame:Molten Drone", 0, -10 },{ "c:Dust:Swarm", 0, -12 } },           1.4f, -18 },
            { "Holy Light",  43, 4.0f, { { "c:Choir:Requiem", 0, -10 },        { "c:Flame:Cathedral Bell", 0, -4 },   { "c:Dust:Frozen Choir", 7, -8 },  { "c:Dust:Shimmer Motes", 12, -10 } },  3.4f, -12 },
            { "Dark Curse",  44, 4.0f, { { "c:Relic:Reverse Swell", -5, -6 },  { "c:Legion:Doom Bell", -7, -3 },      { "c:Choir:Abyss Monks", -12, -8 },{ "c:Geiger:Crystal Probe", -5, -14 } },3.0f, -14 },
            { "Arcane Zap",  45, 1.8f, { { "c:Idol:Hiss Riser Noise", 0, -10 },{ "c:Flame:Laser Zap", 0, -3 },        { "c:Codex:Whisper Air", 0, -12 }, { "c:Noise:Starfield", 7, -12 } },      1.2f, -19 },
            { "Summoning",   46, 5.0f, { { "c:Codex:Gong Bloom Rise", -5, -6 },{ "m:Deadfall:The gate falls", -3, 0 },{ "c:Choir:War Chant", -7, -8 },   { "c:Dust:Thick Cloud", 0, -12 } },     3.4f, -13 } },
          { { "Flooded Crypt", 51, 24.0f, { { "c:Noise:Brown Rumble", -5, -6 }, { "c:Breath:Cave Wind", -5, -12 }, { "c:Geiger:Crystal Probe", 0, -12 }, { "m:Deadfall:Drowned bell", -5, -10 } }, 3.4f, -10 },
            { "Night Forest",  52, 24.0f, { { "c:Noise:Soft Air", -5, -10 },    { "c:Noise:Solar Wind", 0, -14 },  { "c:Dust:Plucked Spray", 12, -10 },  { "c:Breath:Temple Flute", 0, -14 } },     2.0f, -15 },
            { "Forge",         53, 20.0f, { { "c:Noise:Campfire", -3, -6 },     { "c:Noise:Brown Rumble", 0, -12 },{ "c:Iron:Anvil Ring", 0, -8 },       { "m:Testudo:Whole legion", -12, -12 } },  1.6f, -16 },
            { "War Camp",      54, 28.0f, { { "c:Noise:Campfire", 0, -8 },      { "c:Noise:Soft Air", -7, -12 },   { "c:Legion:War Toms", -5, -12 },     { "c:Breath:Deep Horn", -5, -10 } },       2.6f, -13 },
            { "Reactor",       55, 20.0f, { { "c:Noise:Dead Channel", -12, -10 },{ "c:Geiger:Hot Zone", 0, -16 },  { "c:Geiger:Tick Trail", -5, -12 },   { "c:Idol:Epic Sub", -12, -8 } },          2.2f, -15 },
            { "High Peaks",    56, 28.0f, { { "c:Noise:Solar Wind", -3, -8 },   { "c:Noise:Tuned Howl", -5, -12 }, { "c:Iron:Great Bell", -5, -16 },     { "c:Choir:Ghost Sigh", 0, -14 } },        4.0f, -10 } } };
        return all[std::clamp (instrument, 0, kInstruments - 1)];
    }

    // ---------- what the window sets. Amounts are 0..1; 0.5 is as the preset made it, but the effect's (1 = all of it)
    struct PartSet
    {
        Ref source; std::string file; std::shared_ptr<const dsp::Wave> wave; double waveRate = 48000.0;      // file and wave: what "Your file" plays
        int fx = -1, fxPreset = 0; float knob = 0.5f, level = 0.5f, fxAmount = 1.0f; bool mute = false, solo = false;
    };
    struct Settings
    {
        int instrument = 0, preset = 0; std::array<PartSet, kParts> part; std::array<float, kBig> big { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
        float distance = 1.0f, mark = 0.5f;      // metres, 1..50. mark: Whoosh's pass, Creature's bend, Machine's end of the run
        void load (int i)
        {
            preset = std::clamp (i, 0, (int) presets (instrument).size() - 1); const auto& p = presets (instrument)[(size_t) preset];
            for (int q = 0; q < kParts; ++q) { part[(size_t) q] = {}; part[(size_t) q].source = refOf (p.part[q].source); }
            big.fill (0.5f); distance = 1.0f; mark = 0.5f;
        }
        Settings() { load (0); }
        explicit Settings (int which) : instrument (which) { load (0); }
    };

    struct Hit
    {
        std::vector<float> audio; double sr = 48000.0; float peakDb = -120.0f, loudDb = -120.0f;
        std::array<std::array<float, kBins>, kParts> shape {};     // each part's peaks over the length, to draw
        int instrument = 0, loopFrom = 0, loopTo = 0;              // frames; loopTo 0: does not loop
        int frames() const { return (int) audio.size() / 2; }
        double seconds() const { return frames() / sr; }
    };

    namespace dsp
    {
        using Wave = std::vector<float>;                 // interleaved stereo
        inline void filter (Wave& x, double sr, double f, bool high)      // second order Butterworth
        {
            const double w = 2.0 * 3.14159265358979 * std::min (f, sr * 0.45) / sr, c = std::cos (w), a = std::sin (w) / std::sqrt (2.0), a0 = 1 + a;
            const double b1 = (high ? -(1 + c) : (1 - c)) / a0, b0 = std::abs (b1) * 0.5, a1 = -2 * c / a0, a2 = (1 - a) / a0;
            for (int ch = 0; ch < 2; ++ch) { double z1 = 0, z2 = 0; for (size_t i = (size_t) ch; i < x.size(); i += 2) { const double in = x[i], y = b0 * in + z1; z1 = b1 * in - a1 * y + z2; z2 = b0 * in - a2 * y; x[i] = (float) y; } }
        }
        inline float peak (const Wave& x) { float p = 0; for (float v : x) p = std::max (p, std::abs (v)); return p; }
        inline Wave pitched (const Wave& x, double semi)      // tape style: down is longer and bigger
        {
            const double r = std::pow (2.0, semi / 12.0); const int n = (int) x.size() / 2, m = (int) (n / r);
            if (std::abs (semi) < 0.001 || n < 4) return x;
            Wave y ((size_t) m * 2);
            for (int i = 0; i < m; ++i)
            {
                const double at = i * r; const int k = (int) at; const float t = (float) (at - k);
                for (int c = 0; c < 2; ++c)
                {
                    const auto s = [&] (int j) { return x[(size_t) (std::clamp (j, 0, n - 1) * 2 + c)]; };
                    const float a = s (k - 1), b = s (k), d = s (k + 1), e = s (k + 2);
                    y[(size_t) (i * 2 + c)] = b + 0.5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a)));
                }
            }
            return y;
        }
        inline void die (Wave& x, double sr, double t60, double hold)      // a hit dies away; some presets drone on
        {
            const size_t h = (size_t) (hold * sr); const float k = (float) std::exp (-6.9 / (t60 * sr)); float g = 1;
            for (size_t i = h; i < x.size() / 2; ++i) { x[i * 2] *= g; x[i * 2 + 1] *= g; g *= k; }
        }
        inline void land (Wave& x)      // a falling weight starts where it lands, not where it is let go
        {
            const int n = (int) x.size() / 2, w = 960; std::vector<double> e;
            for (int i = 0; i + w < n; i += 240) { double s = 0; for (int k = i * 2; k < (i + w) * 2; ++k) s += (double) x[(size_t) k] * x[(size_t) k]; e.push_back (s); }
            if (e.empty()) return;
            const double top = *std::max_element (e.begin(), e.end()) * 0.36;      // 0.6 of the loudest, as a power
            size_t i = 0; while (i < e.size() && e[i] <= top) ++i;
            const int from = std::max (0, (int) i * 240 - 240);
            x.erase (x.begin(), x.begin() + from * 2);
        }
        inline void add (Wave& bus, const Wave& x, float db, int at = 0, float pan = 0)
        {
            const float g = std::pow (10.0f, db / 20.0f), l = g * (1 - std::max (0.0f, pan)), r = g * (1 + std::min (0.0f, pan));
            for (size_t i = 0; i + 1 < x.size() && (size_t) at * 2 + i + 1 < bus.size(); i += 2) { bus[(size_t) at * 2 + i] += x[i] * l; bus[(size_t) at * 2 + i + 1] += x[i + 1] * r; }
        }
        inline void fft (std::vector<std::complex<float>>& a, bool back)
        {
            const size_t n = a.size();
            for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
            for (size_t len = 2; len <= n; len <<= 1)
            {
                const double ang = (back ? 2 : -2) * 3.14159265358979 / (double) len; std::vector<std::complex<float>> w (len / 2);
                for (size_t k = 0; k < len / 2; ++k) w[k] = { (float) std::cos (ang * (double) k), (float) std::sin (ang * (double) k) };
                for (size_t i = 0; i < n; i += len) for (size_t k = 0; k < len / 2; ++k) { const auto u = a[i + k], v = a[i + k + len / 2] * w[k]; a[i + k] = u + v; a[i + k + len / 2] = u - v; }
            }
        }
        inline void convolve (Wave& x, const Wave& ir)      // each side by its own side of ir; x keeps its length
        {
            const size_t n = x.size() / 2, m = ir.size() / 2; size_t size = 1; while (size < n + m) size <<= 1;
            for (size_t c = 0; c < 2; ++c)
            {
                std::vector<std::complex<float>> a (size), b (size);
                for (size_t i = 0; i < n; ++i) a[i] = x[i * 2 + c];
                for (size_t i = 0; i < m; ++i) b[i] = ir[i * 2 + c];
                fft (a, false); fft (b, false); for (size_t i = 0; i < size; ++i) a[i] *= b[i]; fft (a, true);
                for (size_t i = 0; i < n; ++i) x[i * 2 + c] = a[i].real() / (float) size;
            }
        }
        struct Rand { std::uint32_t s; float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s / 4294967296.0); } };
    }

    namespace dsp
    {
        // x over and over to n frames, each pass faded into the last
        inline Wave fill (const Wave& x, int n)
        {
            const int m = (int) x.size() / 2; Wave y ((size_t) n * 2, 0.0f); if (m < 64) return y;
            const int over = std::max (32, m / 4), step = m - over;
            for (int at = 0; at < n; at += step)
                for (int i = 0; i < m && at + i < n; ++i)
                {
                    float g = 1; if (at > 0 && i < over) g = std::sin (1.5707963f * (float) i / (float) over); if (i > m - over) g *= std::cos (1.5707963f * (float) (i - (m - over)) / (float) over);
                    y[(size_t) ((at + i) * 2)] += x[(size_t) (i * 2)] * g; y[(size_t) ((at + i) * 2 + 1)] += x[(size_t) (i * 2 + 1)] * g;
                }
            return y;
        }
        // n frames read from x at a speed that changes: rate(seconds). Past the end it wraps
        template <class F> Wave bent (const Wave& x, int n, double sr, F&& rate)
        {
            const int m = (int) x.size() / 2; Wave y ((size_t) n * 2, 0.0f); if (m < 4) return y; double at = 0;
            for (int i = 0; i < n; ++i)
            {
                const int k = (int) at % m, j = (k + 1) % m; const float t = (float) (at - (int) at);
                for (int c = 0; c < 2; ++c) y[(size_t) (i * 2 + c)] = x[(size_t) (k * 2 + c)] + t * (x[(size_t) (j * 2 + c)] - x[(size_t) (k * 2 + c)]);
                at += std::max (0.02, (double) rate (i / sr));
            }
            return y;
        }
        template <class F> void shape (Wave& x, double sr, F&& gain) { for (size_t i = 0; i < x.size() / 2; ++i) { const float g = (float) gain (i / sr); x[i * 2] *= g; x[i * 2 + 1] *= g; } }
        // balance that moves: pan(seconds) -1 left .. 1 right
        template <class F> void sweep (Wave& x, double sr, F&& pan) { for (size_t i = 0; i < x.size() / 2; ++i) { const float p = (float) pan (i / sr); x[i * 2] *= 1 - std::max (0.0f, p); x[i * 2 + 1] *= 1 + std::min (0.0f, p); } }
        inline void drive (Wave& x, float k) { if (k <= 0.01f) return; const float p = peak (x); if (p <= 1.0e-6f) return; const float a = 1 + k * 8, norm = std::tanh (a); for (auto& v : x) v = p * std::tanh (a * v / p) / norm; }
        // a short piece of x, dying away: a click, a grain, an event
        inline Wave piece (const Wave& x, double sr, double secs, double t60)
        {
            Wave y (x.begin(), x.begin() + (long) std::min (x.size(), (size_t) (secs * sr) * 2)); die (y, sr, t60, 0.0);
            const size_t fade = std::min (y.size() / 2, (size_t) (0.005 * sr)); for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; const size_t a = y.size() / 2 - 1 - i; y[a * 2] *= g; y[a * 2 + 1] *= g; }
            return y;
        }
        // a slow random line, 0 mean, -1..1, at about hz
        inline std::vector<float> wander (int n, double sr, double hz, Rand& r)
        {
            std::vector<float> y ((size_t) n); const int step = std::max (1, (int) (sr / std::max (0.05, hz))); float a = 0, b = r() * 2 - 1;
            for (int i = 0; i < n; ++i) { if (i % step == 0) { a = b; b = r() * 2 - 1; } const float t = (float) (i % step) / (float) step; y[(size_t) i] = a + (b - a) * t * t * (3 - 2 * t); }
            return y;
        }
    }

    // ---------- renders sounds, keeping the sources it has already made. One thread at a time
    class Maker
    {
    public:
        std::shared_ptr<const Hit> make (const Settings& s, double sr, int take = 0)
        {
            using namespace dsp;
            const int in = std::clamp (s.instrument, 0, kInstruments - 1);
            const auto& p = presets (in)[(size_t) std::clamp (s.preset, 0, (int) presets (in).size() - 1)];
            const auto big = [&s] (int k) { return s.big[(size_t) k] - 0.5f; };
            bool anySolo = false; for (const auto& q : s.part) anySolo = anySolo || q.solo;
            const auto heard = [&] (int q) { const auto& set = s.part[(size_t) q]; return ! (set.mute || (anySolo && ! set.solo)); };
            const double away = std::log (std::max (1.0f, s.distance)) / std::log (50.0);
            Rand rnd { p.seed * 2654435761u + (std::uint32_t) take * 40503u + 1u };

            double secs = p.secs, roomSecs = p.roomSecs; float roomDb = p.roomDb, want = -10.0f, brute = 0;
            switch (in)
            {
                case iImpact: { const double longer = std::pow (2.0, big (5) * 2.0); secs = p.secs * longer * std::pow (2.0, big (0)); roomSecs *= longer; roomDb += big (5) * 12.0f; brute = big (3); want = -10.0f + brute * 6.0f; break; }
                case iWhoosh: secs = p.secs * std::pow (2.0, -big (0) * 1.6) * std::pow (2.0, big (5) * 0.8); roomDb += big (5) * 16.0f; want = -12.0f; break;
                case iCreature: secs = p.secs * std::pow (2.0, big (5) * 1.4); want = -11.0f; break;
                case iMachine: want = -13.0f; break;
                case iMagic: secs = p.secs * std::pow (2.0, big (5) * 1.4); roomSecs *= std::pow (2.0, big (5)); roomDb += big (5) * 10.0f; want = -11.0f; break;
                case iWorld: secs = std::clamp (p.secs * std::pow (2.0, big (5) * 1.6), 8.0, 48.0); roomDb += big (0) * 20.0f; roomSecs *= std::pow (2.0, big (0)); want = -22.0f; break;
            }
            const int n = (int) (secs * sr); const size_t len = (size_t) n * 2;
            std::array<Wave, kParts> bus; for (auto& b : bus) b.assign (len, 0.0f);
            auto hit = std::make_shared<Hit>(); hit->sr = sr; hit->instrument = in;

            std::array<std::shared_ptr<const Wave>, kParts> src; std::array<float, kParts> db {}, semi {}, knob {};
            for (int q = 0; q < kParts; ++q)
            {
                const auto& set = s.part[(size_t) q];
                db[(size_t) q] = p.part[q].db + (set.level - 0.5f) * 24.0f; knob[(size_t) q] = set.knob - 0.5f;
                semi[(size_t) q] = set.source.group == refOf (p.part[q].source).group ? p.part[q].semi : 0.0f;      // a preset's tuning goes with its kind of source
                if (heard (q)) src[(size_t) q] = set.source.group < 0 ? own (set, sr) : raw (set.source, sr, take);
                if (src[(size_t) q] == nullptr) src[(size_t) q] = std::make_shared<Wave>();
            }

            if (in == iImpact)
            {
                const float hard = big (1), weight = big (2), scat = s.big[4];
                for (int q = 0; q < kParts; ++q)
                {
                    if (! heard (q)) continue;
                    float d = db[(size_t) q], st = semi[(size_t) q] - big (0) * 12.0f; const float k = knob[(size_t) q];
                    if (q == 0) d += hard * 16.0f;
                    if (q == 2) { d += weight * 20.0f; st -= k * 14.0f; }
                    Wave x = pitched (*src[(size_t) q], st);
                    if (q == 0) { die (x, sr, 0.5, 0.04); filter (x, sr, 300.0 * std::pow (2.0, k * 4.0), true); add (bus[0], x, d); }
                    if (q == 1)
                    {
                        die (x, sr, 0.75 * secs * std::pow (2.0, k * 3.0), 0.04);
                        Wave wide = x; filter (x, sr, 50, true); add (bus[1], x, d);
                        filter (wide, sr, 90, true); add (bus[1], wide, d - 9, (int) (0.011 * sr), 0.5f); add (bus[1], wide, d - 10, (int) (0.017 * sr), -0.5f);
                    }
                    if (q == 2) { land (x); die (x, sr, 0.85 * secs, 0.12); filter (x, sr, 2500, false); add (bus[2], x, d); }
                    if (q == 3)
                    {
                        die (x, sr, 0.9 * secs, 0.2); filter (x, sr, 200, true);
                        const int falls = (int) std::lround (s.part[3].knob * 10.0f);
                        for (int f = 0; f < falls; ++f)
                        {
                            const double at = 0.05 + (0.052 + 0.156 * scat) * f + rnd() * 0.16 * scat;
                            add (bus[3], x, d - 2.0f * (float) f, (int) (at * sr), (rnd() * 2 - 1) * 1.6f * scat);
                        }
                    }
                }
            }
            else if (in == iWhoosh)
            {
                const float speed = big (0), size = big (1), close = big (2), dop = s.big[3], turb = s.big[4], tail = big (5);
                const double pass = secs * (0.2 + 0.6 * s.mark), width = secs * 0.22 * std::pow (2.0, -close * 1.6 - speed * 0.6);
                const auto bump = [&] (double t, double l, double r) { const double u = (t - pass) / (t < pass ? l : r); return std::exp (-u * u); };
                for (int q = 0; q < kParts; ++q)
                {
                    if (! heard (q)) continue;
                    const float k = knob[(size_t) q]; float st = semi[(size_t) q] - size * 14.0f; if (q == 1 || q == 2) st += k * 24.0f;
                    const Wave long_ = fill (pitched (*src[(size_t) q], st), n * 2);
                    Wave x = bent (long_, n, sr, [&] (double t) { return 1.0 - dop * 0.3 * std::tanh ((t - pass) / (width * 0.7)); });
                    const auto gusts = wander (n, sr, 7.0 + 30.0 * turb, rnd);
                    shape (x, sr, [&] (double t) { return 1.0 + turb * 0.9 * gusts[(size_t) std::min (n - 1, (int) (t * sr))]; });
                    if (q == 0) { filter (x, sr, 2400.0 * std::pow (2.0, k * 6.0), false); filter (x, sr, 60, true); shape (x, sr, [&] (double t) { return bump (t, width * 1.2, width); }); }
                    if (q == 1) shape (x, sr, [&] (double t) { return bump (t, width * 0.6, width * 0.5); });
                    if (q == 2) shape (x, sr, [&] (double t) { return bump (t, width * 1.7, width * 1.4); });
                    if (q == 3) { const double long2 = std::max (0.1, (secs - pass) * (0.3 + 1.4 * s.part[3].knob + tail)); shape (x, sr, [&] (double t) { return t < pass ? std::exp (-(pass - t) / (width * 0.3)) : std::exp (-4.0 * (t - pass) / long2); }); }
                    if (q < 3) sweep (x, sr, [&] (double t) { return 0.8 * std::tanh ((t - pass) / (width * 1.2)); });
                    add (bus[(size_t) q], x, db[(size_t) q] + (q == 1 ? close * 8.0f : 0.0f));
                }
            }
            else if (in == iCreature)
            {
                const float size = big (0), anger = s.big[1], pitch = big (2), mouth = s.big[3], wet = s.big[4];
                struct Cry { double at, long_, bend; }; std::vector<Cry> cry = { { 0.02, 0.14, 0.10 }, { 0.20, 0.10, 0.06 }, { 0.36, 0.52, 0.12 + 0.35 * (s.mark - 0.5) } };
                if (take > 0) for (auto& c : cry) { c.at += (rnd() - 0.5) * 0.03; c.long_ *= 0.85 + 0.3 * rnd(); c.bend += (rnd() - 0.5) * 0.08; }
                const auto env = [&] (double t) { for (const auto& c : cry) { const double u = (t / secs - c.at) / c.long_; if (u > 0 && u < 1) return std::pow (std::sin (3.14159265 * u), 0.6) * (c.long_ > 0.3 ? 1.0 : 0.7); } return 0.0; };
                const auto curve = [&] (double t) { for (const auto& c : cry) { const double u = (t / secs - c.at) / c.long_; if (u > 0 && u < 1) return 1.0 + c.bend * std::sin (3.14159265 * u) - c.bend * 0.8 * u; } return 1.0; };
                for (int q = 0; q < kParts; ++q)
                {
                    if (! heard (q)) continue;
                    const float k = knob[(size_t) q]; float st = semi[(size_t) q] - size * 16.0f + pitch * 14.0f; if (q == 0) st += k * 16.0f; if (q == 2) st -= k * 14.0f + 2.0f;
                    Wave x = bent (fill (pitched (*src[(size_t) q], st), n * 2), n, sr, curve);
                    if (q == 3)
                    {
                        const auto bubble = wander (n, sr, 14.0 + 30.0 * wet, rnd);
                        shape (x, sr, [&] (double t) { const double b = 1.0 + (wet + k) * 1.2 * bubble[(size_t) std::min (n - 1, (int) (t * sr))]; const double quiet = 1.0 - env (t); return std::max (0.0, b) * (0.15 + 0.85 * quiet) * std::min (1.0, t * 20.0) * std::min (1.0, (secs - t) * 6.0); });
                        filter (x, sr, 180, true);
                    }
                    else
                    {
                        if (q == 1)
                        {
                            Wave low = x, high = x; const double open = std::pow (2.0, (mouth - 0.5) * 1.4 + k * 1.4);
                            filter (low, sr, 750 * open, false); filter (low, sr, 350 * open, true); filter (high, sr, 2600 * open, false); filter (high, sr, 1300 * open, true);
                            for (size_t i = 0; i < x.size(); ++i) x[i] = low[i] * 2.2f + high[i] * 1.1f;
                        }
                        if (q == 2) filter (x, sr, 420, false);
                        const auto rough = wander (n, sr, 45.0 + 30.0 * anger, rnd);
                        shape (x, sr, [&] (double t) { return env (t) * std::max (0.0, 1.0 + (anger - 0.3) * 1.1 * rough[(size_t) std::min (n - 1, (int) (t * sr))]); });
                        if (q < 2) drive (x, (anger - 0.35f) * 0.8f);
                    }
                    add (bus[(size_t) q], x, db[(size_t) q]);
                }
            }
            else if (in == iMachine)
            {
                const float speed = big (0), size = big (1), load = s.big[2], wear = s.big[3], loose = s.big[4], swing = s.big[5];
                const double mul = std::pow (2.0, speed * 2.0), start = 0.35 + 0.2 * load, stop = 0.5 + 0.3 * load;
                const double end = std::clamp (secs - stop - secs * 0.35 * (1.0 - s.mark), start + 1.0, secs - stop);
                const auto run = [&] (double t) { return t < start ? t / start : t > end ? std::max (0.0, 1.0 - (t - end) / stop) : 1.0; };
                const float tune = -size * 14.0f - (load - 0.5f) * 7.0f;
                for (int q = 0; q < kParts; ++q)
                {
                    if (! heard (q)) continue;
                    const float k = knob[(size_t) q]; const float st = semi[(size_t) q] + tune; const float d = db[(size_t) q];
                    if (q == 0)
                    {
                        const auto jit = wander (n, sr, 6.0, rnd);
                        Wave x = bent (fill (pitched (*src[0], st + k * 14.0f + speed * 7.0f), n * 2), n, sr, [&] (double t) { return (0.45 + 0.55 * run (t)) * (1.0 + wear * 0.09 * jit[(size_t) std::min (n - 1, (int) (t * sr))]); });
                        shape (x, sr, [&] (double t) { return std::pow (run (t), 1.5); }); add (bus[0], x, d);
                    }
                    if (q == 1)
                    {
                        const double gap = 1.0 / (7.0 * mul * std::pow (2.0, k * 2.4)); int beat = 0;
                        const Wave click = piece (pitched (*src[1], st), sr, 0.2, 0.12);
                        for (double t = 0.02; t < end + stop * 0.7; ++beat)
                        {
                            const double r = std::max (0.25, run (t)); const double at = t + (beat % 2 == 1 ? swing * 0.45 * gap : 0.0) + (rnd() - 0.5) * wear * 0.3 * gap;
                            add (bus[1], wear > 0.55 ? pitched (click, (rnd() - 0.5) * wear * 3.0) : click, d - (beat % 4 == 0 ? 0.0f : 2.0f + 4.0f * swing) - (float) ((1 - run (t)) * 8), (int) (std::max (0.0, at) * sr), (beat % 2 ? 0.2f : -0.2f));
                            t += gap / r;
                        }
                    }
                    if (q == 2)
                    {
                        Wave x = bent (fill (pitched (*src[2], st), n * 2), n, sr, [&] (double t) { return 0.8 + 0.2 * run (t) + 0.06 * std::sin (t * 2.3); });
                        const double hz = (0.6 + 1.6 * (k + 0.5)) * mul;
                        shape (x, sr, [&] (double t) { return run (t) * std::pow (std::max (0.0, std::sin (3.14159265 * std::fmod (t * hz * 0.5 + 0.1, 1.0))), 3.0); });
                        drive (x, load * 0.5f); add (bus[2], x, d + (load - 0.5f) * 14.0f);
                    }
                    if (q == 3)
                    {
                        const int count = (int) (secs * 22.0 * loose * std::max (0.0f, s.part[3].knob));
                        const Wave bit = piece (pitched (*src[3], st), sr, 0.25, 0.14);
                        for (int f = 0; f < count; ++f) { const double at = rnd() * (end + stop * 0.5); add (bus[3], wear > 0.3f ? pitched (bit, (rnd() - 0.5) * 8.0 * wear) : bit, d - 10.0f * rnd() - (float) ((1 - run (at)) * 8), (int) (at * sr), rnd() * 1.4f - 0.7f); }
                    }
                }
                if (wear > 0.5f) for (auto& b : bus) drive (b, (wear - 0.5f) * 0.6f);
                hit->loopFrom = (int) (start * sr); hit->loopTo = std::min (n - 1, (int) (end * sr));
            }
            else if (in == iMagic)
            {
                const float power = big (0), purity = s.big[1], spark = s.big[3], dark = s.big[4], tail = big (5);
                const double go = std::min (secs * 0.7, 0.2 + 2.4 * std::pow ((double) s.big[2], 1.5));
                for (int q = 0; q < kParts; ++q)
                {
                    if (! heard (q)) continue;
                    const float k = knob[(size_t) q]; const float st = semi[(size_t) q] - dark * 7.0f; const float d = db[(size_t) q];
                    if (q == 0)
                    {
                        Wave x = bent (fill (pitched (*src[0], st), n * 3), n, sr, [&] (double t) { return 0.7 + (0.5 + 1.2 * (k + 0.5)) * std::pow (std::min (1.0, t / go), 2.0); });
                        shape (x, sr, [&] (double t) { return t < go ? std::pow (t / go, 2.2) : std::exp (-(t - go) * 40.0); }); add (bus[0], x, d);
                    }
                    if (q == 1)
                    {
                        Wave x = pitched (*src[1], st); die (x, sr, 0.7 * (secs - go), 0.05); filter (x, sr, 40.0 * std::pow (2.0, std::max (0.0f, k) * 6.0), true); drive (x, std::max (0.0f, power) * 0.6f);
                        add (bus[1], x, d + power * 10.0f, (int) (go * sr));
                        if (power > 0) { Wave low = pitched (*src[1], st - 12.0); filter (low, sr, 220, false); die (low, sr, 0.6 * (secs - go), 0.05); add (bus[1], low, d - 14.0f + power * 24.0f, (int) (go * sr)); }
                    }
                    if (q == 2)
                    {
                        const double long_ = std::max (0.2, (secs - go) * (0.4 + 1.2 * (k + 0.5)));
                        Wave x = fill (pitched (*src[2], st), n); Wave y ((size_t) n * 2, 0.0f); add (y, x, 0, (int) (go * sr));
                        shape (y, sr, [&] (double t) { return t < go ? 0.0 : std::min (1.0, (t - go) * 5.0) * std::exp (-3.5 * (t - go) / long_); }); add (bus[2], y, d);
                    }
                    if (q == 3)
                    {
                        const int count = (int) (90.0 * spark * s.part[3].knob * std::max (0.3, secs - go));
                        const Wave grain = piece (pitched (*src[3], st + 12.0), sr, 0.12, 0.09);
                        for (int f = 0; f < count; ++f) { const double u = rnd() * rnd(); add (bus[3], pitched (grain, std::floor (rnd() * 4) * 3.0 + (rnd() - 0.5) * (1.0 - purity)), d - 18.0f * (float) u - 4.0f * rnd(), (int) ((go + u * (secs - go)) * sr), rnd() * 1.6f - 0.8f); }
                    }
                }
                for (auto& b : bus) { drive (b, (0.5f - purity) * 0.8f); if (dark > 0) filter (b, sr, 18000.0 * std::pow (2.0, -dark * 6.0), false); }
                (void) tail;
            }
            else
            {
                const float dense = s.big[1], weather = big (2), life = s.big[3], unease = s.big[4];
                const double often = (0.25 + 1.5 * dense) * (0.3 + 1.4 * life);
                for (int q = 0; q < kParts; ++q)
                {
                    if (! heard (q)) continue;
                    const float k = knob[(size_t) q]; const float st = semi[(size_t) q] - (unease - 0.5f) * 8.0f; const float d = db[(size_t) q];
                    if (q < 2)
                    {
                        const auto drift = wander (n, sr, 0.4, rnd), gust = wander (n, sr, 0.25 + 0.5 * dense, rnd);
                        Wave x = bent (fill (pitched (*src[(size_t) q], st), n * 2), n, sr, [&] (double t) { return 1.0 + (double) unease * 0.05 * drift[(size_t) std::min (n - 1, (int) (t * sr))]; });
                        if (q == 0) { filter (x, sr, 3000.0 * std::pow (2.0, k * 5.0), false); add (bus[0], x, d); }
                        else { shape (x, sr, [&] (double t) { return std::max (0.0, 1.0 + (0.6 + 1.6 * (k + 0.5)) * gust[(size_t) std::min (n - 1, (int) (t * sr))]); }); add (bus[1], x, d + weather * 24.0f); }
                    }
                    else
                    {
                        const bool near_ = q == 2; const double rate = (near_ ? 0.9 : 0.22) * often * 2.0 * s.part[(size_t) q].knob;
                        const int count = std::max (rate > 0 ? 1 : 0, (int) std::lround (secs * rate));
                        Wave one = piece (pitched (*src[(size_t) q], st), sr, near_ ? 1.2 : 4.0, near_ ? 0.9 : 3.0);
                        if (! near_) filter (one, sr, 1800, false);
                        for (int f = 0; f < count; ++f) { const double at = (f + rnd()) / count * (secs - (near_ ? 1.2 : 3.5)); add (bus[(size_t) q], pitched (one, (rnd() - 0.5) * (2.0 + 6.0 * unease)), d - 9.0f * rnd(), (int) (std::max (0.0, at) * sr), (rnd() * 2 - 1) * (near_ ? 0.9f : 0.5f)); }
                    }
                }
            }

            for (int q = 0; q < kParts; ++q) if (heard (q)) effect (bus[(size_t) q], sr, s.part[(size_t) q]);

            Wave mix (len, 0.0f), send (len, 0.0f);
            for (int q = 0; q < kParts; ++q) for (size_t i = 0; i < len; ++i) mix[i] += bus[(size_t) q][i];
            const int heavy = in == iImpact ? 2 : -1;      // Impact's Boom stays nearly dry
            for (size_t i = 0; i < len; ++i) send[i] = mix[i] - (heavy >= 0 ? bus[(size_t) heavy][i] : 0.0f);
            filter (send, sr, 150, true); if (heavy >= 0) for (size_t i = 0; i < len; ++i) send[i] += 0.25f * bus[(size_t) heavy][i];
            const float dryPeak = peak (mix);
            if (dryPeak > 1.0e-6f)
            {
                const int m = (int) (roomSecs * sr);
                Rand nr { p.seed * 7919u + 3u }; Wave ir ((size_t) m * 2);
                for (int i = 0; i < m; ++i) { const float e = (float) std::exp (-6.9 * i / (double) m); for (int c = 0; c < 2; ++c) ir[(size_t) (i * 2 + c)] = (nr() * 2 - 1) * 1.7f * e; }
                filter (ir, sr, 5000, false); filter (ir, sr, 120, true);
                std::fill (ir.begin(), ir.begin() + std::min (ir.size(), (size_t) (0.012 * sr) * 2), 0.0f);
                for (const auto& tap : { std::pair<double, float> { 0.013, 0.5f }, { 0.021, 0.4f }, { 0.034, 0.32f } }) { const size_t at = (size_t) (tap.first * sr) * 2; if (at + 1 < ir.size()) { ir[at] += tap.second * 6; ir[at + 1] += tap.second * 6; } }
                convolve (send, ir);
                const float wet = std::pow (10.0f, (roomDb + (float) away * 14.0f) / 20.0f) * dryPeak / (peak (send) + 1.0e-9f);
                if (away > 0) filter (mix, sr, 18000.0 / (1.0 + (s.distance - 1.0) * 0.25), false);
                for (size_t i = 0; i < len; ++i) mix[i] = mix[i] * (1.0f - 0.6f * (float) away) + send[i] * wet;
                filter (mix, sr, 18, true);
                if (in == iWorld) { const float g = std::pow (10.0f, std::min (want - loudness (mix, sr), -4.0f - 20.0f * std::log10 (peak (mix) + 1.0e-9f)) / 20.0f); for (auto& v : mix) v = std::clamp (v * g, -0.891f, 0.891f); }
                else master (mix, sr, brute, want);
            }
            if (in == iWorld)      // the whole of it goes round: its first second and a half is faded into its end
            {
                const int over = (int) (1.5 * sr); hit->loopFrom = over; hit->loopTo = n - 1;
            }
            if (hit->loopTo > 0)      // the end of the loop leads into its beginning
            {
                const int a = hit->loopFrom, b = hit->loopTo, k = std::min ({ a, b - a, (int) ((in == iWorld ? 1.5 : 0.08) * sr) });
                for (int i = 0; i < k; ++i) { const float u = (float) (i + 1) / (float) k, out = std::cos (1.5707963f * u), in_ = std::sin (1.5707963f * u); for (int c = 0; c < 2; ++c) { auto& v = mix[(size_t) ((b - k + i) * 2 + c)]; v = std::clamp (v * out + mix[(size_t) ((a - k + i) * 2 + c)] * in_, -0.891f, 0.891f); } }
            }
            if (in != iWorld) { const int fade = std::min (n, (int) (0.25 * sr)); for (int i = 0; i < fade; ++i) { const float g = (float) (fade - 1 - i) / (float) fade; mix[(size_t) ((n - fade + i) * 2)] *= g; mix[(size_t) ((n - fade + i) * 2 + 1)] *= g; } }
            for (int q = 0; q < kParts; ++q)
                for (int b = 0; b < kBins; ++b)
                {
                    float top = 0; for (size_t i = len * (size_t) b / kBins; i < len * (size_t) (b + 1) / kBins; ++i) top = std::max (top, std::abs (bus[(size_t) q][i]));
                    hit->shape[(size_t) q][(size_t) b] = dryPeak > 1.0e-6f ? std::min (1.0f, top / dryPeak) : 0.0f;
                }
            hit->peakDb = 20.0f * std::log10 (peak (mix) + 1.0e-6f); hit->loudDb = loudness (mix, sr); hit->audio = std::move (mix);
            return hit;
        }

    private:
        static float loudness (const dsp::Wave& x, double sr)      // the loudest 0.4 s, as RMS of the two sides together
        {
            const int n = (int) x.size() / 2, w = (int) (0.4 * sr), hop = (int) (0.05 * sr); double best = 0;
            for (int i = 0; i == 0 || i + w < n; i += hop) { double s = 0; const int e = std::min (n, i + w); for (int k = i; k < e; ++k) { const double m = 0.5 * (x[(size_t) (k * 2)] + x[(size_t) (k * 2 + 1)]); s += m * m; } best = std::max (best, s / std::max (1, w)); }
            return (float) (10.0 * std::log10 (best + 1.0e-12));
        }
        static void master (dsp::Wave& x, double sr, float brute, float want)      // saturation, then a look-ahead limiter to -1 dB
        {
            const float pk = dsp::peak (x); if (pk <= 1.0e-6f) return;
            const float k = 1.3f * std::pow (2.0f, brute * 4.0f), norm = std::tanh (k);
            for (auto& v : x) v = std::tanh (k * v / pk) / norm;
            const int n = (int) x.size() / 2, hold = (int) (0.02 * sr), smooth = (int) (0.01 * sr); const float ceil = 0.891f;
            dsp::Wave y;
            std::vector<float> need ((size_t) n), low ((size_t) n), stack; std::vector<int> q ((size_t) n);
            for (float drive = 1.0f; drive <= 2.01f; drive += 0.1f)
            {
                y = x;
                for (int i = 0; i < n; ++i) need[(size_t) i] = std::min (1.0f, ceil / (std::max (std::abs (x[(size_t) (i * 2)]), std::abs (x[(size_t) (i * 2 + 1)])) * drive + 1.0e-9f));
                int head = 0, back = 0;      // the least of need over `hold` samples around each one
                for (int i = 0, j = 0; i < n; ++i)
                {
                    for (; j < n && j <= i + hold / 2; ++j) { while (back > head && need[(size_t) q[(size_t) (back - 1)]] >= need[(size_t) j]) --back; q[(size_t) back++] = j; }
                    while (q[(size_t) head] < i - hold / 2) ++head;
                    low[(size_t) i] = need[(size_t) q[(size_t) head]];
                }
                double sum = 0; int from = 0, to = 0;
                for (int i = 0; i < n; ++i)
                {
                    for (; to < n && to <= i + smooth / 2; ++to) sum += low[(size_t) to];
                    for (; from < i - smooth / 2; ++from) sum -= low[(size_t) from];
                    const float g = (float) (sum / (to - from)) * drive;
                    for (int c = 0; c < 2; ++c) y[(size_t) (i * 2 + c)] = std::clamp (x[(size_t) (i * 2 + c)] * g, -ceil, ceil);
                }
                if (loudness (y, sr) > want) break;
            }
            x = std::move (y);
        }

        // one of Cabal's effects over a part, by one of its presets
        void effect (dsp::Wave& x, double sr, const PartSet& set)
        {
            if (set.fx < 0 || set.fx >= kEffects || set.fxAmount <= 0.001f || x.empty()) return;
            vary::Sound s = vary::plain(); modules::values (modules::effect (set.fx, std::clamp (set.fxPreset, 0, modules::kEach - 1)), 0, [&s] (int c, float v) { s.set (c, v); });
            const int n = (int) x.size() / 2; std::vector<float> l ((size_t) n), r ((size_t) n);
            for (int i = 0; i < n; ++i) { l[(size_t) i] = x[(size_t) (i * 2)]; r[(size_t) i] = x[(size_t) (i * 2 + 1)]; }
            if (fx == nullptr || fxRate != sr) { fx = std::make_unique<Effects>(); fx->seed (1); fx->prepare (sr); fxRate = sr; }
            fx->reset(); fx->note (60, true);
            float* ch[8] = { l.data(), r.data(), nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };
            fx->process (ch, 2, nullptr, nullptr, s.st, s.host.data(), 120.0, 0.0, n);
            const float a = std::clamp (set.fxAmount, 0.0f, 1.0f);
            for (int i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) { const float wet = (c ? r : l)[(size_t) i]; auto& v = x[(size_t) (i * 2 + c)]; v += ((std::isfinite (wet) ? wet : 0.0f) - v) * a; }
        }

        static void trim (dsp::Wave& x)      // to its onset, peak 1
        {
            const float pk = dsp::peak (x); if (pk <= 1.0e-6f) return;
            size_t on = 0; while (on + 1 < x.size() && std::abs (x[on]) <= 0.03f * pk && std::abs (x[on + 1]) <= 0.03f * pk) on += 2;
            x.erase (x.begin(), x.begin() + (long) on); for (auto& v : x) v /= pk;
        }
        static std::shared_ptr<const dsp::Wave> own (const PartSet& set, double sr)      // the loaded file, at this rate
        {
            if (set.wave == nullptr) return nullptr;
            auto x = std::make_shared<dsp::Wave> (dsp::pitched (*set.wave, 12.0 * std::log2 (set.waveRate / sr))); trim (*x); return x;
        }
        std::shared_ptr<const dsp::Wave> raw (Ref src, double sr, int take)
        {
            const auto key = std::make_tuple (src.group, src.item, (int) sr, take);
            if (auto it = kept.find (key); it != kept.end()) return it->second;
            auto x = std::make_shared<dsp::Wave> (src.group < kEngineSources ? cabal (src, sr, take) : machine (src, sr, take));
            trim (*x);
            if (kept.size() > 24) kept.clear();
            kept[key] = x; return x;
        }
        // a note of one of Cabal's sources, held five seconds, on a layer of its own
        dsp::Wave cabal (Ref src, double sr, int take)
        {
            const auto& m = modules::source (src.group, std::clamp (src.item, 0, modules::kEach - 1));
            vary::Sound s = vary::plain(); modules::values (m, 0, [&s] (int c, float v) { s.set (c, v); }); modules::curves (m, 0, s.st);
            s.st.set (glob (uSubFilter), 0); s.st.set (glob (uMonoLow), 0);
            if (shop == nullptr) shop = std::make_unique<vary::Renderer>();
            vary::Clip c; vary::Setup u; u.sr = sr; u.seed = 1u + (std::uint32_t) take;
            if (! shop->render (s, vary::Score::notes ({ 60 }, 5.0, 110, 2), u, c) || c.ch.size() < 2) return {};
            size_t n = c.ch[0].size(); while (n > 0 && std::abs (c.ch[0][n - 1]) < 1.0e-4f && std::abs (c.ch[1][n - 1]) < 1.0e-4f) --n;
            dsp::Wave x (n * 2); for (size_t i = 0; i < n; ++i) { x[i * 2] = c.ch[0][i]; x[i * 2 + 1] = c.ch[1][i]; }
            return x;
        }
        static dsp::Wave machine (Ref src, double sr, int take)
        {
            constexpr double kMax = 6.0; const int m = src.group - kEngineSources;
#define CNC_JOB(ns) const auto& list = ns::presets(); ns::render::Job j; j.params = sk::presetValues (list[(size_t) std::clamp (src.item, 0, (int) list.size() - 1)], ns::kParams, (int) std::size (ns::kParams)); j.sr = sr; j.maxSec = kMax
            switch (m)
            {
                case 0: { CNC_JOB (tst); j.shield = 2; return tst::render::take (j, take); }
                case 1: { CNC_JOB (clt); j.pad = 2; return clt::render::take (j, take); }
                case 2: { CNC_JOB (pal); j.stake = 2; return pal::render::take (j, take); }
                case 3: { CNC_JOB (pal); j.stake = 2; j.stones = true; return pal::render::take (j, take); }
                case 4: { CNC_JOB (spr); j.note = 33; return spr::render::take (j, take); }
                default: { CNC_JOB (dfl); j.note = 28; return dfl::render::take (j, take); }
            }
#undef CNC_JOB
        }
        std::map<std::tuple<int, int, int, int>, std::shared_ptr<const dsp::Wave>> kept;
        std::unique_ptr<vary::Renderer> shop; std::unique_ptr<Effects> fx; double fxRate = 0;
    };
}
