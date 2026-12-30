#pragma once
// Cabal's front: six instruments (Impact, Whoosh, Creature, Machine, Magic, World), each one sound made of four parts. A part plays any
// of Cabal's source presets, any preset of five of the suite's instruments (Testudo, Caltrop, Palisade, Springald, Deadfall) or a WAV
// file, through any one of Cabal's effects. Plain C++ (no JUCE). A sound is rendered whole, then played back; Machine and World loop.
#include "CabalEpic.h"
#include "CabalOtt.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>
#include "CabalVary.h"
#include "CabalModules.h"
#include "CabalVault.h"
#include "TestudoRender.h"
#include "CaltropRender.h"
#include "PalisadeRender.h"
#include "SpringaldRender.h"
#include "DeadfallRender.h"
#include "ReaverDsp.h"      // Whoosh is thrown past you by Reaver's own engine
#include "../../../console2/Warden/Source/WardenLimiter.h"      // the last limiter over a rendered sound (master, guard)

#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
 #include <xmmintrin.h>
 #define CNC_IMPACT_FTZ 1
#endif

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
        if (kind == "c") { for (int e = 0; e < kEngineSources; ++e) if (who == kEngineName[e]) for (int k = 0; k < modules::count (e); ++k) if (name == modules::source (e, k).name) return { e, k }; return { 0, 0 }; }
        for (int m = 0; m < kMachines; ++m)
        {
            if (kind == "s" ? m != 3 : (who != kMachineName[m])) continue;
            const auto& l = machinePresets (m); for (size_t i = 0; i < l.size(); ++i) if (l[i] == name) return { kEngineSources + m, (int) i };
            return { kEngineSources + m, 0 };
        }
        return { 0, 0 };
    }
    inline int itemsIn (int group) { return group < kEngineSources ? modules::count (group) : (int) machinePresets (group - kEngineSources).size(); }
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
        { "Loop", { "Drone", "Pulse", "Swell", "Scatter" }, { "What holds it up", "What keeps time", "What breathes", "Small things on top" }, { "Pitch", "Rate", "Breath", "Amount" },
          { "Speed", "Size", "Intensity", "Wobble", "Scatter", "Swing" } },
        { "Magic", { "Charge", "Release", "Aura", "Sparkle" }, { "The gathering", "The moment it goes", "What hangs in the air", "What it scatters" }, { "Rise", "Snap", "Air", "Amount" },
          { "Power", "Purity", "Charge", "Sparkle", "Darkness", "Tail" } },
        { "World", { "Bed", "Weather", "Near", "Far" }, { "What never stops", "What comes and goes", "Small things close by", "Big things far off" }, { "Colour", "Gusts", "Often", "Often" },
          { "Space", "Density", "Weather", "Life", "Unease", "Length" } } };

    // ---------- presets
    struct PresetPart { const char* source; float semi, db; int fx = -1, fxPreset = 0; float fxAmount = 1.0f, knob = 0.5f; };      // what a card starts with
    struct Preset { const char* name; std::uint32_t seed; float secs; PresetPart part[kParts]; float roomSecs, roomDb; std::array<float, kBig> big { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f }; float mark = 0.5f, bend = 0.5f; };
}
#include "ImpactMore.h"
namespace cnc::impact
{
    inline const std::vector<Preset>& presets (int instrument)
    {
        // Effects by number: 0 Drive, 1 Chorus, 2 Transient, 3 EQ, 4 Compressor, 5 Tape stop, 6 Delay, 7 Grain, 8 Afterimage, 9 Reverb
        static std::vector<Preset> all[kInstruments] = {
          { { "Stone Slam", 1, 3.6, { { "m:Testudo:Roof clap", -2, -4, 2, 10, 1, 0.6 },
                { "m:Springald:Saw pit", -5, -2, 0, 2, 0.6, 0.4 },
                { "m:Deadfall:Let it fall", 0, 0, 3, 0, 1, 0.6 },
                { "s:Palisade:Marble stairs", -3, -12, 9, 2, 0.4, 0.6 } },
              1.8, -19, {{ 0.58, 0.62, 0.66, 0.62, 0.55, 0.52 }} },
            { "Metal Crush", 2, 3.4, { { "m:Caltrop:Six irons", -7, -5, 0, 4, 0.55, 0.6 },
                { "m:Palisade:Forge row", -12, -1, 4, 1, 1, 0.65 },
                { "m:Deadfall:Switchyard", 0, -1, 4, 3, 1, 0.55 },
                { "s:Palisade:Rust chimes", -5, -13, 6, 3, 0.35 } },
              2.0, -18, {{ 0.55, 0.7, 0.62, 0.7, 0.55, 0.55 }} },
            { "Timber Break", 3, 2.8, { { "m:Palisade:Dry sticks", -3, -1, 2, 1, 1, 0.55 },
                { "m:Springald:Broken stairs", -4, -1, 0, 1, 0.7, 0.4 },
                { "m:Deadfall:Torn in two", 0, -4, 3, 0, 0.8, 0.55 },
                { "s:Palisade:Dry sticks", -5, -9, 7, 0, 0.35, 0.8 } },
              1.1, -20, {{ 0.52, 0.65, 0.58, 0.65, 0.62, 0.45 }} },
            { "Deep Drop", 4, 5.2, { { "m:Testudo:Shield clap", -7, -8, 2, 0, 1 },
                { "m:Deadfall:Drowned bell", -5, -5, 9, 10, 0.35, 0.65 },
                { "m:Deadfall:The gate falls", -3, 0, 4, 3, 1, 0.7 },
                { "c:Idol:Epic Sub", -12, -6, 0, 1, 0.5, 0.4 } },
              3.6, -14, {{ 0.62, 0.4, 0.74, 0.55, 0.45, 0.65 }} },
            { "Giant Stomp", 5, 3.4, { { "m:Testudo:Whole legion", -9, -5, 4, 1, 1 },
                { "m:Springald:Ripping chain", -7, -3, 0, 2, 1, 0.4 },
                { "m:Deadfall:Fault line", -2, 0, 2, 3, 1, 0.7 },
                { "c:Legion:Earth Rumble", -7, -8, 3, 0, 1, 0.6 } },
              1.6, -19, {{ 0.7, 0.55, 0.75, 0.62, 0.5, 0.55 }} },
            { "War Blast", 6, 4.4, { { "m:Testudo:Tight clap", -4, -3, 2, 8, 1, 0.65 },
                { "m:Springald:Torn sail", -12, 0, 0, 4, 0.6 },
                { "m:Deadfall:Let it fall", -5, -1, 4, 5, 1, 0.65 },
                { "s:Palisade:Dry sticks", -12, -10, 6, 12, 0.4, 0.6 } },
              3.0, -13, {{ 0.6, 0.62, 0.68, 0.75, 0.58, 0.65 }} },
            { "Trailer Braam Hit", 7, 5.0, { { "c:Iron:War Drum", -5, -3, 2, 10, 1, 0.55 },
                { "c:Flame:Infernal Brass", -12, -4, 0, 10, 1, 0.6 },
                { "c:Flame:Doom Sub", -7, -1, 4, 3, 1, 0.65 },
                { "c:Witness:Giant Drop", -5, -10, 9, 10, 0.5 } },
              3.4, -13, {{ 0.66, 0.55, 0.72, 0.68, 0.4, 0.7 }} },
            { "Earth Splitter", 8, 4.6, { { "c:Legion:Boom Drum", -7, -3, 4, 13, 1, 0.55 },
                { "c:Iron:Stone Crush", -10, -2, 0, 13, 1, 0.4 },
                { "c:Legion:Earth Rumble", -12, -1, 3, 0, 1, 0.75 },
                { "s:Palisade:Avalanche", -7, -8, 7, 12, 0.5, 0.8 } },
              2.4, -17, {{ 0.68, 0.6, 0.8, 0.72, 0.75, 0.62 }} },
            { "Iron Gate", 9, 3.8, { { "c:Iron:War Anvil", -5, -4, 2, 1, 1, 0.6 },
                { "m:Deadfall:Iron gate", -5, -1, 0, 2, 0.6 },
                { "c:Iron:Tomb Door", -4, -3, 4, 10, 1, 0.62 },
                { "m:Caltrop:Broken gate", -9, -12, 6, 1, 0.3, 0.4 } },
              2.6, -15, {{ 0.58, 0.68, 0.66, 0.62, 0.35, 0.58 }} },
            { "Bone Breaker", 10, 2.2, { { "c:Iron:Bone Snap", -2, 0, 2, 8, 1, 0.62 },
                { "m:Testudo:Tight clap", -7, -4, 0, 4, 0.5, 0.35 },
                { "m:Deadfall:Kick on stone", -4, 0, 4, 2, 1, 0.55 },
                { "c:Iron:Coffin Wood", -7, -8, 7, 4, 0.3 } },
              0.8, -21, {{ 0.48, 0.8, 0.6, 0.7, 0.45, 0.35 }} },
            { "Meteor Strike", 57, 6.0, { { "c:Noise:Lava Flow", -5, -6, 0, 11, 1, 0.45 },
                { "c:Iron:Colossus Gong", -12, -4, 2, 10, 1, 0.6 },
                { "m:Deadfall:Long 808", -5, 0, 4, 3, 1, 0.72 },
                { "c:Noise:Brown Rumble", -7, -6, 3, 11, 1, 0.9 } },
              3.8, -12, {{ 0.72, 0.6, 0.82, 0.72, 0.7, 0.72 }} },
            { "Siege Wall Falls", 58, 5.6, { { "m:Testudo:War toms", -7, -5, 4, 1, 1, 0.45 },
                { "m:Deadfall:Tumbledown", -4, -2, 0, 1, 0.6, 0.4 },
                { "m:Deadfall:Three weights", -5, 0, 3, 0, 1, 0.66 },
                { "s:Palisade:Falling stone", -7, -6, 9, 2, 0.45, 0.9 } },
              3.0, -15, {{ 0.65, 0.5, 0.76, 0.65, 0.9, 0.68 }} } },
          { { "Blade Past the Ear", 11, 1.3, { { "c:Noise:Soft Air", 0, -1, 3, 4, 1, 0.68 },
                { "c:Iron:Sword Glass", 0, -8, 2, 2, 0.6, 0.58 },
                { "c:Strings:Wire Scream", 0, -13, 0, 1, 1, 0.55 },
                { "c:Idol:Epic Sub", -5, -10, 4, 3, 1, 0.35 } },
              1.0, -19, {{ 0.66, 0.46, 0.72, 0.62, 0.45, 0.45 }}, 0.5, 0.55 },
            { "Heavy Swing", 12, 1.8, { { "c:Noise:Brown Rumble", 0, 0, 4, 1, 1, 0.58 },
                { "c:Legion:Scrap Smash", -7, -8, 0, 2, 1, 0.35 },
                { "c:Flame:Doom Sub", -5, -4, 3, 0, 1, 0.4 },
                { "c:Legion:Earth Rumble", 0, -8, 4, 5, 1, 0.6 } },
              1.6, -17, {{ 0.4, 0.74, 0.66, 0.58, 0.55, 0.52 }}, 0.52, 0.5 },
            { "Arrow Flight", 13, 0.9, { { "c:Breath:Cave Wind", 7, -3, 3, 4, 1, 0.65 },
                { "m:Caltrop:Six irons", 5, -10, 2, 1, 1, 0.55 },
                { "c:Breath:Bone Whistle", 0, -12, 6, 3, 0.4, 0.55 },
                { "c:Noise:Brown Rumble", 0, -10, 4, 3, 1 } },
              0.8, -21, {{ 0.8, 0.4, 0.68, 0.66, 0.3, 0.4 }}, 0.48, 0.42 },
            { "Spell Rush", 14, 2.4, { { "c:Noise:Solar Wind", 0, -3, 1, 1, 1, 0.6 },
                { "c:Choir:Ghost Sigh", -5, -6, 9, 6, 0.45, 0.4 },
                { "c:Idol:Arcane Supersaw", -5, -13, 1, 3, 0.6, 0.55 },
                { "c:Dust:Reverse Inhale", 0, -7, 6, 13, 0.35, 0.6 } },
              3.0, -13, {{ 0.55, 0.55, 0.6, 0.6, 0.62, 0.65 }}, 0.55, 0.65 },
            { "Chain Whip", 15, 1.1, { { "c:Noise:Soft Air", 3, -5, 2, 0, 1, 0.62 },
                { "m:Springald:Ripping chain", 0, -2, 4, 2, 1, 0.52 },
                { "c:Strings:Buzz Sitar", -7, -11, 0, 5, 0.6, 0.4 },
                { "m:Springald:Torn sail", -5, -8, 3, 0, 1 } },
              1.0, -19, {{ 0.68, 0.58, 0.72, 0.56, 0.4, 0.4 }}, 0.58, 0.62 },
            { "Dragon Wing", 16, 2.6, { { "c:Noise:Dragon Hiss", -7, -3, 4, 11, 1, 0.55 },
                { "c:Breath:Beast Growl", -12, -7, 0, 1, 1, 0.4 },
                { "c:Idol:Reese Wall", -12, -9, 1, 1, 0.6, 0.38 },
                { "c:Dust:Swarm", -5, -14, 7, 8, 0.5 } },
              2.4, -15, {{ 0.38, 0.8, 0.62, 0.5, 0.66, 0.58 }} },
            { "Titan Pass", 17, 3.0, { { "c:Noise:Brown Rumble", -7, 0, 3, 0, 1, 0.52 },
                { "c:Iron:Colossus Gong", -12, -7, 4, 10, 1, 0.4 },
                { "c:Idol:Sync Behemoth", -17, -8, 0, 1, 1, 0.4 },
                { "c:Legion:Earth Rumble", -5, -9, 9, 10, 0.35, 0.6 } },
              2.6, -15, {{ 0.3, 0.85, 0.74, 0.55, 0.45, 0.62 }}, 0.52, 0.48 },
            { "Fly-by Jet", 18, 1.8, { { "c:Noise:Solar Wind", 0, -2, 1, 3, 0.7, 0.66 },
                { "c:Idol:Super Saws", -12, -9, 0, 2, 1, 0.42 },
                { "c:Codex:Sync Siren", -12, -12, 4, 1, 1, 0.4 },
                { "c:Noise:Brown Rumble", 0, -5, 3, 0, 1, 0.6 } },
              2.0, -17, {{ 0.72, 0.55, 0.78, 0.85, 0.3, 0.55 }}, 0.5, 0.3 },
            { "Shield Throw", 19, 1.4, { { "c:Noise:Soft Air", -3, -3, 4, 0, 1, 0.58 },
                { "c:Iron:Shield Clang", -5, -9, 6, 3, 0.4, 0.45 },
                { "c:Breath:Bass Reed", -7, -10, 0, 1, 1, 0.4 },
                { "m:Caltrop:Cinder ride", -5, -14, 7, 3, 0.3 } },
              1.4, -18, {{ 0.62, 0.56, 0.68, 0.64, 0.38, 0.48 }}, 0.46, 0.75 },
            { "Fireball", 20, 2.2, { { "c:Noise:Lava Flow", -3, -2, 4, 1, 1, 0.6 },
                { "c:Flame:Molten Drone", -7, -5, 0, 4, 0.55, 0.4 },
                { "c:Flame:Furnace Breath", -12, -9, 7, 13, 0.45, 0.42 },
                { "c:Noise:Brown Rumble", -5, -3, 3, 0, 1, 0.6 } },
              2.0, -16, {{ 0.45, 0.68, 0.65, 0.55, 0.8, 0.6 }}, 0.55, 0.55 },
            { "Trailer Riser Pass", 59, 4.0, { { "c:Idol:Hiss Riser Noise", 0, -5, 1, 0, 1, 0.62 },
                { "c:Witness:Reverse Suck", -5, -6, 9, 6, 0.5, 0.45 },
                { "c:Flame:Infernal Brass", -12, -9, 0, 1, 1, 0.38 },
                { "c:Flame:Doom Sub", -7, -4, 4, 3, 1, 0.55 } },
              3.6, -13, {{ 0.22, 0.7, 0.65, 0.45, 0.45, 0.72 }}, 0.72, 0.6 },
            { "Ghost Scythe", 60, 2.0, { { "c:Breath:Cave Wind", 0, -2, 4, 5, 1, 0.55 },
                { "c:Strings:Cursed Cello", -7, -8, 8, 2, 0.45, 0.45 },
                { "c:Choir:Ghost Sigh", -7, -9, 6, 5, 0.4 },
                { "c:Idol:Epic Sub", -10, -8, 0, 1, 0.4, 0.4 } },
              3.0, -12, {{ 0.58, 0.6, 0.7, 0.7, 0.35, 0.68 }}, 0.45, 0.85 } },
          { { "Cellar Hound", 21, 3.4, { { "c:Legion:FM Monster", 0, -3, 4, 12, 1 },
                { "c:Choir:Demon Voice", -5, -4, 0, 1, 1, 0.58 },
                { "c:Breath:Beast Growl", -12, -3, 3, 0, 1, 0.65 },
                { "c:Breath:Cave Wind", 0, -14, 9, 3, 0.3, 0.4 } },
              1.4, -19, {{ 0.62, 0.68, 0.44, 0.5, 0.52, 0.52 }} },
            { "Deep Troll", 22, 4.0, { { "c:Breath:Deep Horn", -5, -2, 0, 2, 0.6, 0.4 },
                { "c:Choir:Abyss Monks", -7, -4, 4, 5, 1, 0.45 },
                { "c:Legion:Pulse Voice Golem", -12, -7, 4, 3, 1, 0.68 },
                { "c:Noise:Brown Rumble", 0, -13, 3, 0, 1, 0.4 } },
              2.2, -16, {{ 0.74, 0.55, 0.38, 0.42, 0.55, 0.58 }} },
            { "Imp", 23, 1.8, { { "c:Legion:Abyss Talker", 9, -3, 4, 2, 1, 0.58 },
                { "c:Choir:Shout", 7, -6, 0, 5, 0.5, 0.55 },
                { "c:Flame:Static Demon", 0, -13, 2, 1, 1, 0.45 },
                { "c:Noise:Soft Air", 0, -16, 6, 3, 0.3 } },
              0.8, -21, {{ 0.3, 0.65, 0.66, 0.6, 0.5, 0.45 }} },
            { "Bone Bird", 24, 2.6, { { "c:Breath:Shrieker", 5, -3, 4, 1, 1, 0.62 },
                { "c:Choir:Tongue Morph", 5, -6, 6, 1, 0.3, 0.55 },
                { "c:Strings:Cursed Cello", 0, -9, 0, 1, 1 },
                { "c:Noise:Soft Air", 5, -15, 3, 8, 1, 0.4 } },
              1.8, -17, {{ 0.42, 0.6, 0.7, 0.72, 0.35, 0.5 }}, 0.75, 0.5 },
            { "Swamp Thing", 25, 3.8, { { "c:Legion:Abyss Talker", -7, -3, 4, 1, 1, 0.45 },
                { "c:Choir:Ghost Sigh", -10, -5, 1, 7, 0.45, 0.35 },
                { "c:Flame:Molten Drone", -12, -6, 3, 0, 1, 0.65 },
                { "c:Dust:Gravel Spill", 0, -10, 4, 9, 1, 0.65 } },
              1.6, -18, {{ 0.68, 0.48, 0.42, 0.35, 0.88, 0.55 }}, 0.3, 0.5 },
            { "War Beast", 26, 4.4, { { "c:Flame:Hell Bass", 0, -3, 4, 12, 1, 0.55 },
                { "c:Choir:War Chant", -12, -3, 0, 2, 0.6, 0.55 },
                { "c:Legion:Buzz Voice Daemon", -12, -5, 4, 3, 1, 0.65 },
                { "c:Noise:Dead Channel", 0, -18, 9, 0, 0.4, 0.4 } },
              2.6, -15, {{ 0.72, 0.78, 0.42, 0.58, 0.55, 0.62 }}, 0.65, 0.5 },
            { "Dragon Roar", 27, 5.0, { { "c:Breath:Beast Growl", -7, -1, 3, 12, 1, 0.55 },
                { "c:Legion:Dragon Horns", -12, -3, 0, 12, 1, 0.65 },
                { "c:Flame:Doom Sub", -7, -2, 3, 0, 1, 0.62 },
                { "c:Noise:Dragon Hiss", -3, -10, 9, 11, 0.4, 0.55 } },
              3.0, -14, {{ 0.82, 0.85, 0.4, 0.65, 0.45, 0.68 }}, 0.7, 0.5 },
            { "Abyss Leviathan", 28, 6.0, { { "c:Noise:Void Howl", -12, -4, 4, 5, 1 },
                { "c:Idol:Reese Wall", -19, -5, 1, 11, 0.5, 0.4 },
                { "c:Choir:Abyss Monks", -12, -4, 9, 1, 0.45, 0.7 },
                { "c:Witness:Sub Shadow", -7, -7, 4, 3, 1 } },
              3.8, -11, {{ 0.9, 0.45, 0.28, 0.32, 0.65, 0.72 }}, 0.25, 0.5 },
            { "Orc Captain", 29, 2.4, { { "c:Choir:Shout", -7, -2, 4, 2, 1, 0.45 },
                { "c:Choir:War Chant", -7, -5, 0, 5, 0.45 },
                { "c:Breath:Bass Reed", -12, -5, 3, 0, 1, 0.6 },
                { "c:Legion:Water Rods Bowed", -5, -15, 2, 0, 1, 0.4 } },
              1.0, -20, {{ 0.58, 0.72, 0.48, 0.55, 0.4, 0.4 }} },
            { "Night Stalker", 30, 3.2, { { "c:Choir:Solo Cantor", -12, -6, 1, 6, 0.55, 0.45 },
                { "c:Breath:Muted Plea", -10, -4, 0, 1, 1, 0.4 },
                { "c:Breath:Dark Chalumeau", -17, -5, 4, 3, 1, 0.65 },
                { "c:Dust:Stutter Teeth", -5, -11, 6, 5, 0.4, 0.55 } },
              2.4, -15, {{ 0.55, 0.4, 0.5, 0.4, 0.72, 0.55 }}, 0.2, 0.5 },
            { "Hive Queen", 61, 3.6, { { "c:Legion:FM Monster", -5, -3, 4, 1, 1, 0.6 },
                { "c:Dust:Swarm", 0, -8, 7, 6, 0.45, 0.6 },
                { "c:Idol:Sync Ripper", -17, -8, 0, 6, 0.4, 0.55 },
                { "c:Geiger:Insect Static", -7, -13, 1, 13, 0.45 } },
              2.0, -16, {{ 0.68, 0.7, 0.58, 0.76, 0.8, 0.58 }}, 0.6, 0.5 },
            { "Stone Golem", 62, 4.2, { { "c:Iron:Stone Crush", -10, -4, 0, 13, 1, 0.4 },
                { "c:Choir:Abyss Monks", -17, -5, 0, 2, 1, 0.35 },
                { "c:Idol:Epic Sub", -7, -3, 4, 3, 1, 0.68 },
                { "s:Palisade:Marble stairs", -12, -9, 7, 12, 0.45, 0.6 } },
              2.2, -17, {{ 0.86, 0.58, 0.3, 0.38, 0.2, 0.55 }}, 0.4, 0.5 } },
          { { "Rusted Winch", 31, 4.4, { { "c:Idol:Reese Wall", -12, -6, 4, 3, 1, 0.45 },
                { "m:Caltrop:Six irons", -5, -5, 2, 0, 1, 0.45 },
                { "c:Strings:Cursed Cello", -7, -7, 0, 2, 1, 0.45 },
                { "c:Geiger:Geiger Debris", -5, -13, 4, 0, 1, 0.55 } },
              1.0, -21, {{ 0.45, 0.62, 0.7, 0.7, 0.58, 0.4 }}, 0.62, 0.5 },
            { "Steam Engine", 32, 5.0, { { "c:Noise:Brown Rumble", 0, -3, 4, 1, 1, 0.55 },
                { "m:Testudo:Tight clap", -9, -3, 2, 8, 1, 0.4 },
                { "c:Breath:Bass Reed", -12, -8, 0, 1, 1, 0.55 },
                { "m:Palisade:Dry sticks", -5, -13, 6, 3, 0.3, 0.45 } },
              1.6, -17, {{ 0.5, 0.7, 0.66, 0.45, 0.4, 0.55 }}, 0.65, 0.5 },
            { "Clockwork", 33, 3.8, { { "c:Codex:Deep Table Sub", 0, -12, 3, 0, 1, 0.45 },
                { "c:Geiger:Tick Trail", 0, -2, 2, 1, 1, 0.6 },
                { "c:Strings:Gut Lute", -5, -12, 9, 3, 0.4 },
                { "c:Iron:UI Tap", 5, -10, 6, 8, 0.3 } },
              0.8, -22, {{ 0.58, 0.4, 0.4, 0.2, 0.3, 0.62 }} },
            { "Siege Lift", 34, 5.6, { { "c:Flame:Molten Drone", -12, -6, 4, 3, 1, 0.4 },
                { "m:Springald:Saw pit", -7, -3, 4, 1, 1, 0.4 },
                { "m:Springald:Ripping chain", -9, -5, 0, 2, 1, 0.45 },
                { "c:Legion:Scrap Smash", -9, -11, 9, 4, 0.4, 0.55 } },
              2.2, -16, {{ 0.38, 0.8, 0.8, 0.6, 0.55, 0.4 }}, 0.7, 0.5 },
            { "Broken Servo", 35, 3.2, { { "c:Codex:FM Fang", -12, -7, 0, 6, 0.45 },
                { "c:Geiger:Old Army Meter", -5, -4, 4, 2, 1, 0.6 },
                { "c:Codex:Sync Siren", -12, -11, 7, 4, 0.4 },
                { "c:Dust:Stutter Teeth", 0, -11, 6, 6, 0.3, 0.6 } },
              0.8, -22, {{ 0.62, 0.4, 0.55, 0.9, 0.75, 0.45 }} },
            { "Grinding Mill", 36, 5.6, { { "c:Noise:Worn Cassette", -7, -5, 4, 1, 1 },
                { "c:Iron:Coffin Wood", -12, -3, 2, 0, 1, 0.35 },
                { "c:Legion:Water Rods Bowed", -12, -6, 0, 2, 1, 0.45 },
                { "c:Dust:Gravel Spill", -5, -9, 4, 9, 1, 0.6 } },
              1.4, -18, {{ 0.4, 0.75, 0.75, 0.75, 0.55, 0.5 }} },
            { "War Engine", 37, 6.0, { { "c:Idol:Deadfall Hammer", -17, -5, 4, 13, 1, 0.42 },
                { "c:Iron:War Anvil", -7, -3, 2, 10, 1, 0.38 },
                { "c:Codex:Torn Growl", -12, -8, 0, 2, 1, 0.55 },
                { "s:Palisade:Stone clock", -9, -10, 9, 2, 0.35, 0.65 } },
              2.0, -16, {{ 0.52, 0.82, 0.78, 0.62, 0.62, 0.55 }}, 0.7, 0.5 },
            { "Giant Gears", 38, 6.0, { { "c:Noise:Brown Rumble", -5, -4, 3, 0, 1, 0.4 },
                { "m:Deadfall:Iron gate", -7, -5, 4, 1, 1, 0.3 },
                { "c:Strings:Bass Gut", -12, -7, 0, 1, 1, 0.35 },
                { "c:Iron:Anvil Ring", -12, -12, 9, 1, 0.4 } },
              2.8, -14, {{ 0.28, 0.9, 0.72, 0.5, 0.45, 0.45 }}, 0.7, 0.5 },
            { "Warp Drive", 39, 5.0, { { "c:Idol:Super Saws", -24, -7, 1, 1, 1, 0.55 },
                { "c:Geiger:Tick Trail", -7, -8, 4, 2, 1, 0.72 },
                { "c:Geiger:Reactor Heart", -12, -8, 4, 4, 1, 0.6 },
                { "c:Noise:Solar Wind", -5, -10, 1, 3, 0.5, 0.4 } },
              2.4, -15, {{ 0.75, 0.68, 0.6, 0.25, 0.25, 0.5 }}, 0.75, 0.5 },
            { "Furnace Press", 40, 5.0, { { "c:Noise:Campfire", -5, -6, 4, 1, 1 },
                { "m:Deadfall:War drum", -5, -1, 2, 3, 1, 0.35 },
                { "c:Flame:Doom Sub", -5, -6, 0, 1, 1, 0.6 },
                { "c:Breath:Cave Wind", -7, -14, 6, 0, 0.3, 0.55 } },
              1.8, -17, {{ 0.42, 0.72, 0.82, 0.55, 0.35, 0.4 }}, 0.6, 0.5 },
            { "Motor Pool", 63, 4.6, { { "c:Codex:Torn Growl", -19, -5, 4, 1, 1, 0.55 },
                { "m:Testudo:Finger bones", -5, -5, 2, 1, 1, 0.58 },
                { "c:Breath:Brass Stab", -17, -9, 0, 2, 1 },
                { "m:Caltrop:Bell of wires", -7, -13, 4, 0, 1 } },
              0.9, -21, {{ 0.68, 0.55, 0.58, 0.55, 0.45, 0.72 }} },
            { "Portcullis", 64, 5.0, { { "c:Legion:Water Rods Bowed", -17, -5, 4, 3, 1, 0.45 },
                { "m:Springald:Iron grille", -5, -2, 4, 1, 1, 0.35 },
                { "m:Springald:Bronze doors", -7, -7, 0, 2, 1, 0.4 },
                { "s:Palisade:Rust chimes", -9, -10, 9, 2, 0.4, 0.75 } },
              2.6, -15, {{ 0.36, 0.78, 0.76, 0.8, 0.8, 0.35 }}, 0.8, 0.5 } },
          { { "Frost Ward", 41, 3.6, { { "c:Dust:Reverse Inhale", 5, -7, 1, 0, 1, 0.55 },
                { "c:Codex:Glass Chime Keys", 7, -3, 4, 2, 1 },
                { "c:Iron:Frost Cathedral", 0, -8, 9, 12, 0.4, 0.62 },
                { "c:Legion:Fairy Glitter", 12, -10, 7, 11, 0.45, 0.6 } },
              2.8, -13, {{ 0.6, 0.55, 0.55, 0.7, 0.4, 0.6 }} },
            { "Fire Bolt", 42, 2.6, { { "c:Noise:Campfire", 0, -5, 4, 1, 1, 0.65 },
                { "c:Flame:Impact Clang", -5, -2, 2, 8, 1 },
                { "c:Flame:Molten Drone", 0, -8, 0, 1, 1, 0.45 },
                { "c:Dust:Swarm", 0, -12, 7, 0, 0.4, 0.55 } },
              1.6, -17, {{ 0.72, 0.45, 0.35, 0.55, 0.6, 0.5 }} },
            { "Holy Light", 43, 4.6, { { "c:Choir:Requiem", 0, -9, 1, 1, 1, 0.6 },
                { "c:Flame:Titan Bell", 0, -3, 3, 13, 1, 0.48 },
                { "c:Dust:Frozen Choir", 7, -8, 9, 12, 0.45, 0.65 },
                { "c:Dust:Shimmer Motes", 12, -10, 6, 9, 0.35, 0.55 } },
              3.6, -11, {{ 0.65, 0.85, 0.62, 0.65, 0.3, 0.66 }} },
            { "Dark Curse", 44, 4.6, { { "c:Relic:Reverse Swell", -5, -5, 4, 5, 1, 0.55 },
                { "c:Legion:Doom Bell", -7, -2, 0, 2, 0.6, 0.45 },
                { "c:Choir:Abyss Monks", -12, -6, 3, 0, 1, 0.65 },
                { "c:Geiger:Crystal Probe", -5, -13, 7, 2, 0.45 } },
              3.2, -13, {{ 0.7, 0.35, 0.68, 0.45, 0.72, 0.66 }} },
            { "Arcane Zap", 45, 2.0, { { "c:Idol:Arcane Supersaw", 0, -9, 1, 3, 0.6, 0.65 },
                { "c:Flame:Laser Zap", 0, -2, 2, 8, 1 },
                { "c:Codex:Whisper Air", 0, -12, 6, 2, 0.4 },
                { "c:Noise:Starfield", 7, -12, 7, 3, 0.4, 0.55 } },
              1.4, -18, {{ 0.7, 0.4, 0.28, 0.6, 0.45, 0.45 }} },
            { "Summoning", 46, 5.8, { { "c:Codex:Gong Bloom Rise", -5, -4, 8, 11, 0.45, 0.55 },
                { "m:Deadfall:The gate falls", -3, 0, 4, 3, 1, 0.55 },
                { "c:Choir:War Chant", -7, -6, 9, 11, 0.4, 0.65 },
                { "c:Dust:Thick Cloud", 0, -11, 6, 1, 0.35, 0.55 } },
              3.6, -12, {{ 0.72, 0.5, 0.78, 0.5, 0.62, 0.68 }} },
            { "Thunder Call", 47, 4.4, { { "c:Dust:Rumble Grains", -5, -5, 4, 1, 1, 0.55 },
                { "c:Iron:War Drum", -7, -1, 2, 8, 1, 0.4 },
                { "c:Noise:Brown Rumble", -5, -5, 3, 0, 1, 0.75 },
                { "c:Noise:Storm Front", -5, -9, 9, 10, 0.4, 0.55 } },
              3.0, -14, {{ 0.85, 0.45, 0.45, 0.55, 0.58, 0.62 }} },
            { "Void Rift", 48, 5.0, { { "c:Witness:Reverse Suck", -7, -4, 7, 1, 0.45 },
                { "c:Witness:Giant Drop", -7, -2, 0, 1, 1, 0.45 },
                { "c:Idol:Reese Wall", -19, -6, 1, 2, 1, 0.6 },
                { "c:Noise:Void Howl", -7, -10, 6, 11, 0.4, 0.45 } },
              3.8, -12, {{ 0.82, 0.3, 0.68, 0.4, 0.88, 0.66 }} },
            { "Healing Bloom", 49, 4.2, { { "c:Strings:War Harp", 7, -6, 9, 7, 0.4, 0.55 },
                { "c:Codex:Glass Chime Keys", 0, -5, 6, 9, 0.35, 0.35 },
                { "c:Choir:Valkyrie", -5, -9, 1, 0, 1, 0.6 },
                { "c:Dust:Plucked Spray", 12, -10, 6, 2, 0.4, 0.55 } },
              3.0, -13, {{ 0.45, 0.88, 0.55, 0.72, 0.18, 0.62 }} },
            { "War Spell", 50, 4.0, { { "c:Flame:Infernal Brass", -12, -5, 4, 1, 1, 0.62 },
                { "c:Flame:Impact Clang", -12, -2, 2, 3, 1, 0.4 },
                { "c:Flame:Doom Sub", -7, -4, 3, 0, 1, 0.65 },
                { "m:Caltrop:Broken crash", -5, -13, 4, 9, 1, 0.4 } },
              2.4, -15, {{ 0.92, 0.45, 0.5, 0.55, 0.58, 0.55 }} },
            { "Time Stop", 65, 4.4, { { "c:Witness:Frozen Stretch", -5, -7, 4, 7, 1, 0.65 },
                { "c:Legion:Doom Bell", -12, -3, 5, 0, 0.6, 0.35 },
                { "c:Dust:Time Crawl", -7, -8, 8, 1, 0.4, 0.6 },
                { "c:Iron:Great Bell", -5, -14, 6, 7, 0.35 } },
              3.4, -12, {{ 0.68, 0.6, 0.7, 0.55, 0.55, 0.7 }} },
            { "Soul Drain", 66, 4.8, { { "c:Relic:Reverse Swell", -10, -4, 1, 7, 0.4, 0.6 },
                { "c:Choir:Demon Voice", -12, -5, 0, 2, 0.6, 0.35 },
                { "c:Breath:Muted Plea", -7, -7, 9, 1, 0.45, 0.55 },
                { "c:Idol:Epic Sub", -12, -8, 4, 3, 1, 0.45 } },
              3.0, -14, {{ 0.62, 0.35, 0.85, 0.35, 0.75, 0.55 }} } },
          { { "Flooded Crypt", 51, 24.0, { { "c:Noise:Brown Rumble", -5, -4, 4, 3, 1, 0.4 },
                { "c:Breath:Cave Wind", -5, -11, 1, 2, 1, 0.4 },
                { "c:Geiger:Crystal Probe", 0, -12, 9, 1, 0.45, 0.45 },
                { "m:Deadfall:Drowned bell", -5, -8, 4, 5, 1, 0.4 } },
              3.6, -10, {{ 0.65, 0.45, 0.45, 0.5, 0.62, 0.5 }} },
            { "Night Forest", 52, 24.0, { { "c:Noise:Soft Air", -5, -9, 4, 8, 1, 0.42 },
                { "c:Noise:Solar Wind", 0, -13, 1, 0, 1 },
                { "c:Dust:Plucked Spray", 12, -10, 6, 2, 0.3, 0.55 },
                { "c:Breath:Temple Flute", 0, -13, 9, 8, 0.45, 0.35 } },
              2.0, -15, {{ 0.52, 0.55, 0.45, 0.68, 0.45, 0.5 }} },
            { "Forge", 53, 20.0, { { "c:Noise:Campfire", -3, -4, 4, 1, 1, 0.4 },
                { "c:Noise:Brown Rumble", 0, -9, 3, 0, 1, 0.45 },
                { "c:Iron:Anvil Ring", 0, -7, 9, 4, 0.4, 0.65 },
                { "m:Testudo:Whole legion", -12, -10, 4, 5, 1, 0.45 } },
              1.8, -16, {{ 0.48, 0.68, 0.4, 0.65, 0.45, 0.5 }} },
            { "War Camp", 54, 28.0, { { "c:Noise:Campfire", 0, -7, 4, 0, 1 },
                { "c:Noise:Soft Air", -7, -10, 3, 0, 1, 0.4 },
                { "c:Legion:War Toms", -5, -10, 4, 1, 1, 0.6 },
                { "c:Breath:Deep Horn", -5, -9, 9, 8, 0.5, 0.4 } },
              2.8, -13, {{ 0.62, 0.62, 0.45, 0.68, 0.55, 0.55 }} },
            { "Reactor", 55, 20.0, { { "c:Noise:Dead Channel", -12, -9, 4, 8, 1, 0.4 },
                { "c:Geiger:Hot Zone", 0, -15, 1, 1, 1, 0.55 },
                { "c:Geiger:Tick Trail", -5, -12, 6, 4, 0.35 },
                { "c:Idol:Epic Sub", -12, -5, 4, 3, 1, 0.65 } },
              2.4, -15, {{ 0.55, 0.6, 0.45, 0.55, 0.72, 0.5 }} },
            { "High Peaks", 56, 28.0, { { "c:Noise:Solar Wind", -3, -7, 4, 5, 1 },
                { "c:Noise:Tuned Howl", -5, -11, 1, 2, 1, 0.45 },
                { "c:Iron:Great Bell", -5, -15, 9, 1, 0.45, 0.35 },
                { "c:Choir:Ghost Sigh", 0, -13, 6, 1, 0.35, 0.4 } },
              4.2, -10, {{ 0.8, 0.4, 0.55, 0.4, 0.45, 0.55 }} },
            { "Thunderstorm", 67, 30.0, { { "c:Noise:Storm Front", -7, -8, 3, 8, 1, 0.65 },
                { "c:Noise:Brown Rumble", -7, -3, 4, 1, 1, 0.65 },
                { "c:Iron:Coffin Wood", -5, -11, 6, 0, 0.3, 0.4 },
                { "c:Legion:Earth Rumble", -7, -5, 9, 1, 0.45, 0.6 } },
              3.4, -13, {{ 0.72, 0.7, 0.72, 0.55, 0.55, 0.58 }} },
            { "Dungeon Depths", 68, 24.0, { { "c:Idol:Epic Sub", -12, -7, 4, 3, 1, 0.35 },
                { "c:Breath:Cave Wind", -10, -9, 1, 4, 0.5, 0.4 },
                { "m:Springald:Ripping chain", -7, -13, 9, 2, 0.55, 0.4 },
                { "c:Iron:Tomb Door", -9, -11, 9, 13, 0.4, 0.4 } },
              3.6, -11, {{ 0.68, 0.42, 0.4, 0.45, 0.72, 0.52 }} },
            { "Siege Night", 69, 30.0, { { "c:Noise:Campfire", -5, -8, 4, 1, 1, 0.45 },
                { "c:Noise:Soft Air", -7, -11, 3, 0, 1, 0.4 },
                { "c:Iron:Shield Clang", -9, -12, 9, 0, 0.5, 0.6 },
                { "m:Deadfall:War drum", -7, -5, 4, 5, 1, 0.55 } },
              3.0, -14, {{ 0.66, 0.72, 0.45, 0.7, 0.6, 0.58 }} },
            { "Dragon Lair", 70, 26.0, { { "c:Noise:Lava Flow", -5, -9, 4, 3, 1, 0.4 },
                { "c:Noise:Campfire", -7, -10, 3, 0, 1 },
                { "c:Dust:Gravel Spill", -5, -11, 9, 2, 0.4, 0.4 },
                { "c:Breath:Beast Growl", -12, -6, 9, 11, 0.45, 0.45 } },
              3.4, -12, {{ 0.7, 0.5, 0.5, 0.55, 0.68, 0.52 }} },
            { "Sunken Temple", 71, 28.0, { { "c:Choir:Abyss Monks", -12, -11, 4, 8, 1, 0.4 },
                { "c:Noise:Solar Wind", -7, -12, 1, 2, 1, 0.35 },
                { "c:Flame:Coin Ping", 0, -15, 6, 1, 0.4, 0.4 },
                { "c:Flame:Titan Bell", -12, -9, 9, 13, 0.5, 0.3 } },
              4.0, -10, {{ 0.78, 0.4, 0.42, 0.45, 0.55, 0.55 }} },
            { "Frozen Waste", 72, 24.0, { { "c:Noise:Solar Wind", 0, -6, 3, 9, 1, 0.62 },
                { "c:Noise:Tuned Howl", 0, -10, 4, 5, 1, 0.55 },
                { "c:Dust:Frozen Choir", 5, -12, 6, 9, 0.3, 0.35 },
                { "c:Idol:Wind Noise", -7, -8, 3, 0, 1, 0.3 } },
              3.0, -13, {{ 0.74, 0.48, 0.62, 0.3, 0.58, 0.5 }} } } };
        static const bool more = [] { addPresets (all); return true; }();      // (ImpactMore.h)
        (void) more;
        return all[std::clamp (instrument, 0, kInstruments - 1)];
    }

    // ---------- what the window sets. Amounts are 0..1; 0.5 is as the preset made it, but the effect's (1 = all of it)
    constexpr int kPhrases = 6;
    inline const char* const kPhraseName[kPhrases] = { "Huff and roar", "Long roar", "Double bark", "Snarl", "Dying groan", "Chitter" };
    struct PartSet
    {
        Ref source; std::string file; std::shared_ptr<const dsp::Wave> wave; double waveRate = 48000.0;      // file and wave: what "Your file" plays
        int fx = -1, fxPreset = 0; float knob = 0.5f, level = 0.5f, fxAmount = 1.0f; bool mute = false, solo = false;
    };
    struct Settings
    {
        int instrument = 0, preset = 0; std::array<PartSet, kParts> part; std::array<float, kBig> big { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
        float distance = 1.0f, mark = 0.5f;      // metres, 1..50. mark: Whoosh's pass, Creature's bend, Machine's end of the run
        float bend = 0.5f;                       // Whoosh's path: how it curves (see Way)
        float epic = 0.0f, bass = 0.0f, ott = 0.0f;      // the long tail behind it (trailer()), the sub under it (CabalEpic.h), OTT over it (CabalOtt.h)
        float cut = 0.5f;                        // the Filter knob: below the middle a low-pass closes, above it a high-pass opens
        int phrase = 0;                          // Creature: what it says (kPhraseName)
        void load (int i)
        {
            preset = std::clamp (i, 0, (int) presets (instrument).size() - 1); const auto& p = presets (instrument)[(size_t) preset];
            for (int q = 0; q < kParts; ++q) { auto& c = part[(size_t) q]; const auto& from = p.part[q]; c = {}; c.source = refOf (from.source); c.fx = from.fx; c.fxPreset = from.fxPreset; c.fxAmount = from.fxAmount; c.knob = from.knob; }
            big = p.big; distance = 1.0f; mark = p.mark; bend = p.bend;
            static constexpr float e[kInstruments] = { 0.6f, 0.5f, 0.3f, 0.2f, 0.55f, 0.0f }, b[kInstruments] = { 0.5f, 0.35f, 0.3f, 0.15f, 0.4f, 0.0f }, o[kInstruments] = { 0.4f, 0.3f, 0.35f, 0.2f, 0.3f, 0.0f };
            epic = e[instrument]; bass = b[instrument]; ott = o[instrument];
            phrase = instrument == iCreature ? preset % kPhrases : 0;
            cut = 0.5f;
        }
        Settings() { load (0); }
        explicit Settings (int which) : instrument (which) { load (0); }
    };
    // Surprise me: every knob on the page (and the picture's handle) somewhere new, whatever it was. What is chosen by name stays:
    // the preset, the four sources, their effects, the phrase; and so do mute, solo and the distance. Knobs that can take the sound
    // away (a card's Level, the Filter) keep to the part of their travel where it is still there. The same seed gives the same knobs.
    inline void surprise (Settings& s, std::uint32_t seed)
    {
        std::uint32_t x = seed * 2654435761u + 0x9e3779b9u; if (x == 0) x = 1;
        const auto u = [&x] { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (float) (x / 4294967296.0); }; for (int i = 0; i < 8; ++i) u();
        const auto in = [&u] (float lo, float hi) { return lo + (hi - lo) * u(); };
        for (auto& b : s.big) b = in (0.05f, 0.95f);
        for (auto& c : s.part) { c.knob = in (0.05f, 0.95f); c.level = in (0.32f, 0.68f); const float amount = in (0.15f, 1.0f); if (c.fx >= 0) c.fxAmount = amount; }
        s.mark = in (0.15f, 0.85f); s.bend = in (0.1f, 0.9f);
        const float epic = in (0.0f, 1.0f), bass = in (0.0f, 1.0f), ott = in (0.0f, 0.8f), cut = 0.5f + 0.5f * (in (-0.4f, 0.4f) + in (-0.4f, 0.4f));      // the Filter is mostly near its middle
        s.cut = cut; if (s.instrument != iWorld) { s.epic = epic; s.bass = bass; s.ott = ott; }      // the World's sound does not use those three
    }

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

    // ---------- Whoosh's path: Reaver's, seen from above (metres; you stand at 0, 0 and up is ahead). One cubic Bezier, the same either
    // side of its middle, walked by the Scythe's swing curve (fastest in the middle). The middle is nearest, straight ahead, and is the
    // pass: the swing lasts twice the longer side of it and a run-up for the delay, and the sound is cut out of the swing around it
    struct Way
    {
        std::array<float, 8> node; double secs, pass, swing, nearest;
        Way (const Settings& s, double length, double passShare, double bend) : secs (length), pass (passShare * length), swing (2.0 * (std::max (passShare, 1.0 - passShare) + 0.15) * length)
        {
            nearest = 0.9 * std::pow (9.0, 0.5 - (double) s.big[2]);
            const double across = 3.2 * std::pow (2.0, (double) s.big[0] - 0.5), ends = nearest + (bend - 0.3) * (bend < 0.3 ? 2.2 : 4.0), mid = (4.0 * nearest - ends) / 3.0, in = across * (0.45 - 0.25 * bend);
            node = { (float) -across, (float) ends, (float) -in, (float) mid, (float) in, (float) mid, (float) across, (float) ends };
        }
        std::pair<double, double> at (double time) const      // where it is at a time in the sound
        {
            double x, y; rvr::Dsp::bezier (node.data(), rvr::Dsp::curve (rvr::sScythe, 0.5 + (time - pass) / swing), x, y); return { x, y };
        }
        double fastest() const      // metres a second
        {
            double top = 0; const double dt = swing / 200.0;
            for (int i = 0; i < 200; ++i) { const auto a = at (pass - swing * 0.5 + i * dt), b = at (pass - swing * 0.5 + (i + 1) * dt); top = std::max (top, std::hypot (b.first - a.first, b.second - a.second) / dt); }
            return top;
        }
    };
    inline double wayPass (const Settings& s) { return 0.2 + 0.6 * s.mark; }      // as a share of the sound

    // ---------- renders sounds, keeping the sources it has already made. One thread at a time
    // Tiny numbers in a dying tail are very slow on a PC, and a render runs on its own thread: flush them to zero while it works.
    struct NoTiny
    {
       #if CNC_IMPACT_FTZ
        unsigned int was = _mm_getcsr();
        NoTiny() { _mm_setcsr (was | 0x8040u); }
        ~NoTiny() { _mm_setcsr (was); }
       #endif
    };

    class Maker
    {
    public:
        std::shared_ptr<const Hit> make (const Settings& s, double sr, int take = 0)
        {
            const NoTiny noTiny;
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
            if (in == iImpact || in == iMagic) secs += 1.2 * s.epic;      // room for the long tail
            double hitAt = in == iWhoosh ? wayPass (s) * secs : in == iCreature ? (s.phrase == 0 ? 0.36 * secs : 0.02 * secs) : 0.0;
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
                const float speed = big (0), size = big (1), close = big (2), turb = s.big[4], tail = big (5);
                double share = wayPass (s), bend = s.bend, closer = 1.0;
                if (take > 0) { share += (rnd() - 0.5) * 0.04; bend += (rnd() - 0.5) * 0.08; closer = 0.9 + 0.2 * rnd(); }
                Settings mine = s; mine.big[2] = (float) (s.big[2] - std::log (closer) / std::log (9.0));
                const Way way (mine, secs, share, bend);
                const double pass = way.pass, lag = 0.06 * secs + 0.03, long2 = std::max (0.1, (secs - pass) * (0.3 + 1.4 * s.part[3].knob + tail));
                const double beta = std::min (0.45, 0.4 * s.big[3] * std::pow (2.0, (double) speed));      // its speed over sound's, as heard: Doppler, and a little Speed
                for (int q = 0; q < kParts; ++q)
                {
                    if (! heard (q)) continue;
                    const float k = knob[(size_t) q]; float st = semi[(size_t) q] - size * 14.0f; if (q == 1 || q == 2) st += k * 24.0f;
                    const auto gusts = wander (n, sr, 7.0 + 30.0 * turb, rnd);
                    Wave x = thrown (fill (pitched (*src[(size_t) q], st), n * 2), sr, n, way, q, mine, beta, q == 3 ? lag : 0.0);
                    shape (x, sr, [&] (double t)
                    {
                        const int i = std::min (n - 1, (int) (t * sr)); double g = std::max (0.0, 1.0 + turb * 0.9 * gusts[(size_t) i]) * std::pow (std::sin (1.5707963 * std::min (1.0, t / (0.18 * secs))), 2.0);      // it comes from far off
                        if (q == 3) { const double since = t - pass - lag; g *= since < 0 ? std::exp (since / (0.1 * secs)) : std::exp (-4.0 * since / long2); }      // the wake: behind it, and left in the air
                        return g;
                    });
                    if (q == 0) { filter (x, sr, 2400.0 * std::pow (2.0, k * 6.0), false); filter (x, sr, 60, true); }
                    add (bus[(size_t) q], x, db[(size_t) q] + (q == 1 ? close * 8.0f : 0.0f));
                }
            }
            else if (in == iCreature)
            {
                const float size = big (0), anger = s.big[1], pitch = big (2), mouth = s.big[3], wet = s.big[4];
                struct Cry { double at, long_, bend, loud; };
                const double lean = s.mark - 0.5;
                std::vector<Cry> cry;
                switch (s.phrase)
                {
                    case 1: cry = { { 0.02, 0.90, 0.10 + 0.35 * lean, 1.0 } }; break;
                    case 2: cry = { { 0.02, 0.22, 0.22 + 0.3 * lean, 0.9 }, { 0.34, 0.34, 0.30 + 0.3 * lean, 1.0 } }; break;
                    case 3: for (int i = 0; i < 6; ++i) cry.push_back ({ 0.02 + 0.075 * i, 0.07, 0.05 + 0.3 * lean, 0.55 + 0.05 * i }); cry.push_back ({ 0.50, 0.42, 0.18 + 0.3 * lean, 1.0 }); break;
                    case 4: cry = { { 0.03, 0.55, -0.28 + 0.3 * lean, 1.0 }, { 0.66, 0.30, -0.35 + 0.3 * lean, 0.55 } }; break;
                    case 5: for (int i = 0; i < 16; ++i) cry.push_back ({ 0.01 + 0.058 * i + 0.015 * (i % 3), 0.026 + 0.008 * (i % 2), 0.25 * ((i % 4) - 1.5) + lean, i % 5 == 0 ? 1.0 : 0.65 }); break;
                    default: cry = { { 0.02, 0.14, 0.10, 0.7 }, { 0.20, 0.10, 0.06, 0.7 }, { 0.36, 0.52, 0.12 + 0.35 * lean, 1.0 } }; break;
                }
                if (take > 0) for (auto& c : cry) { c.at += (rnd() - 0.5) * 0.03; c.long_ *= 0.85 + 0.3 * rnd(); c.bend += (rnd() - 0.5) * 0.08; }
                const auto env = [&] (double t) { for (const auto& c : cry) { const double u = (t / secs - c.at) / c.long_; if (u > 0 && u < 1) return std::pow (std::sin (3.14159265 * u), 0.6) * c.loud; } return 0.0; };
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
                const double go = std::min (secs * 0.7, 0.2 + 2.4 * std::pow ((double) s.big[2], 1.5)); hitAt = go;
                for (int q = 0; q < kParts; ++q)
                {
                    if (! heard (q)) continue;
                    const float k = knob[(size_t) q]; const float st = semi[(size_t) q] - dark * 7.0f; const float d = db[(size_t) q];
                    if (q == 0)
                    {
                        const double rise = 0.16 * std::clamp (k + 0.5f, 0.0f, 1.0f);
                        Wave x = bent (fill (pitched (*src[0], st), n * 3), n, sr, [&] (double t) { return 0.97 + rise * std::pow (std::min (1.0, t / go), 2.0); });
                        Wave dull = x; filter (dull, sr, 500, false);      // it opens as it gathers
                        for (size_t i = 0; i < x.size(); ++i) { const double u = std::pow (std::min (1.0, (double) (i / 2) / sr / go), 1.6); x[i] = (float) (dull[i] * (1.0 - u) + x[i] * u); }
                        shape (x, sr, [&] (double t) { if (t >= go) return std::exp (-(t - go) * 40.0); const double u = t / go, beat = 3.0 * t + 4.0 * t * u * u; return std::pow (u, 1.8) * (1.0 - 0.45 * u * (0.5 - 0.5 * std::cos (6.283185307 * beat))); }); add (bus[0], x, d);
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

            // each layer keeps to its own place and moment: under a hit the lows are the Boom's and the fall comes after; under a spell's release the Aura stands back
            const auto back = [&] (Wave& x, double at, double secs_, float low)
            {
                const int from = (int) (at * sr), length = (int) (secs_ * sr);
                for (int i = std::max (0, from); i < std::min (n, from + length); ++i) { const float u = (float) (i - from) / (float) length, g = low + (1.0f - low) * u * u; x[(size_t) i * 2] *= g; x[(size_t) i * 2 + 1] *= g; }
            };
            if (in == iImpact) { filter (bus[1], sr, 90, true); filter (bus[3], sr, 280, true); back (bus[3], 0.0, 0.35, 0.25f); }
            if (in == iMagic) { filter (bus[2], sr, 220, true); filter (bus[3], sr, 900, true); back (bus[2], hitAt, 0.45, 0.3f); }
            Wave mix (len, 0.0f), send (len, 0.0f);
            for (int q = 0; q < kParts; ++q) for (size_t i = 0; i < len; ++i) mix[i] += bus[(size_t) q][i];
            const int heavy = in == iImpact ? 2 : -1;      // Impact's Boom stays nearly dry
            for (size_t i = 0; i < len; ++i) send[i] = mix[i] - (heavy >= 0 ? bus[(size_t) heavy][i] : 0.0f);
            filter (send, sr, 150, true); if (heavy >= 0) for (size_t i = 0; i < len; ++i) send[i] += 0.25f * bus[(size_t) heavy][i];
            const float dryPeak = peak (mix);
            if (dryPeak > 1.0e-6f)
            {
                cnc::room::tail (send, sr, (float) roomSecs, p.seed);      // Vault's room (CabalVault.h); the 2.2 dB below: its tail is that much thinner under its peak
                const float wet = std::pow (10.0f, (roomDb + 2.2f + (float) away * 14.0f) / 20.0f) * dryPeak / (peak (send) + 1.0e-9f);
                for (size_t i = 0; i < len; ++i) mix[i] = mix[i] * (1.0f - 0.6f * (float) away) + send[i] * wet;
                if (in != iWorld) trailer (mix, sr, s, hitAt);
                if (away > 0) filter (mix, sr, 18000.0 * std::pow (1.0 / 30.0, away), false);
                if (s.cut < 0.48f) filter (mix, sr, 18000.0 * std::pow (150.0 / 18000.0, (0.48 - s.cut) / 0.48), false);
                if (s.cut > 0.52f) filter (mix, sr, 20.0 * std::pow (200.0, (s.cut - 0.52) / 0.48), true);
                filter (mix, sr, 18, true);
                if (in == iWorld) { const float g = std::pow (10.0f, std::min (want - loudness (mix, sr), -4.0f - 20.0f * std::log10 (peak (mix) + 1.0e-9f)) / 20.0f); for (auto& v : mix) v *= g; }
                else { master (mix, sr, brute, want + 1.5f * s.epic); if (away > 0) { const float g = (float) std::pow (10.0, -9.0 * away / 20.0); for (auto& v : mix) v *= g; } }
            }
            if (in == iWorld)      // the whole of it goes round: its first second and a half is faded into its end
            {
                const int over = (int) (1.5 * sr); hit->loopFrom = over; hit->loopTo = n - 1;
            }
            if (hit->loopTo > 0)      // the end of the loop leads into its beginning
            {
                const int a = hit->loopFrom, b = hit->loopTo, k = std::min ({ a, b - a, (int) ((in == iWorld ? 1.5 : 0.08) * sr) });
                for (int i = 0; i < k; ++i) { const float u = (float) (i + 1) / (float) k, out = std::cos (1.5707963f * u), in_ = std::sin (1.5707963f * u); for (int c = 0; c < 2; ++c) { auto& v = mix[(size_t) ((b - k + i) * 2 + c)]; v = v * out + mix[(size_t) ((a - k + i) * 2 + c)] * in_; } }
            }
            if (in == iWorld || hit->loopTo > 0) guard (mix, sr, hit->loopFrom, hit->loopTo);      // the true peak once more: a loop's two ends add up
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
        // one part of Whoosh through Reaver: its input run down a swing along the way. Reaver does the Doppler delay, both ears,
        // the distance, the weight as it nears, the edge as it speeds up, the whip and sweep, and the swell and gap before the hit.
        // What is added here: the air between (a low-pass that closes with distance) and a stronger lean to the side it is on than a weapon has
        static dsp::Wave thrown (const dsp::Wave& in, double sr, int n, const Way& way, int q, const Settings& s, double beta, double late)
        {
            const float speed = s.big[0] - 0.5f, size = s.big[1] - 0.5f, close = s.big[2] - 0.5f;
            const double swing = way.swing * (q == 3 ? 2.0 : 1.0);      // the wake drifts at half the speed
            const double dop = beta * (q == 3 ? 0.5 : 1.0) * 343.0 / std::max (0.1, way.fastest() / (q == 3 ? 2.0 : 1.0));
            std::array<float, rvr::kNumParams> v {}; for (int i = 0; i < rvr::kNumParams; ++i) v[(size_t) i] = rvr::kParams[i].def;
            const auto pc = [] (double x) { return (float) std::clamp (x, 0.0, 100.0); };
            v[rvr::pSwing] = rvr::sScythe; v[rvr::pTrigger] = rvr::tManual; v[rvr::pPathMode] = 1; v[rvr::pTime] = (float) (swing * 1000.0);
            for (int i = 0; i < 8; ++i) v[(size_t) (rvr::pN0x + i)] = way.node[(size_t) i];
            const double kinetic[kParts] = { 85, 80, 45, 30 }, weight[kParts] = { 35, 60, 35, 15 }, edge[kParts] = { 75, 70, 30, 15 }, whip[kParts] = { 35, 30, 0, 10 }, sweep[kParts] = { 45, 30, 10, 0 };
            v[rvr::pDoppler] = (float) (dop * 100.0);
            v[rvr::pKinetic] = pc (kinetic[q]); v[rvr::pWeight] = pc (weight[q] + size * 80.0); v[rvr::pEdge] = pc (edge[q] + speed * 50.0);
            v[rvr::pWhip] = pc (whip[q] * (1.0 + speed)); v[rvr::pSweep] = pc (sweep[q] * (1.0 + speed));
            if (q < 3) { v[rvr::pSuck] = (float) (std::clamp (0.12 * way.secs, 0.05, 0.5) * 1000.0); v[rvr::pGap] = (float) std::clamp (30.0 * way.secs, 14.0, 60.0); v[rvr::pDepth] = pc (75.0 + close * 40.0); }
            v[rvr::pCeiling] = 0.0f;
            const double top = dop * 12.0 / 343.0;      // seconds of delay at the farthest
            auto reaver = std::make_unique<rvr::Dsp>(); reaver->prepare (sr, std::max (0.06, top + 0.02)); reaver->setHit (0.5); reaver->setParams (v.data()); reaver->command (rvr::cmdFire);
            const int skip = std::max (0, (int) ((swing * 0.5 - way.pass - late) * sr)), lat = reaver->getLatencySamples(), m = (int) in.size() / 2;
            const auto where = [&] (double t) { return way.at (q == 3 ? way.pass + (t - late - way.pass) * 0.5 : t); };
            const auto from = where (0.0); const int lead = (int) (dop * std::hypot (from.first, from.second) / 343.0 * sr);      // so the sound's start is what is heard first
            const float pk = dsp::peak (in); const double down = pk > 1.0e-6f ? 0.08 / pk : 0.0, up = pk > 1.0e-6f ? pk / 0.08 : 0.0;
            dsp::Wave x ((size_t) n * 2, 0.0f); double out[8] {}, air[2] {}, k = 1.0, lean[2] { 1, 1 };
            for (int i = 0; i < skip + n + lat; ++i)
            {
                const int j = ((i - skip + lead) % m + m) % m;
                reaver->process (in[(size_t) j * 2] * down, in[(size_t) j * 2 + 1] * down, out);
                const int at = i - skip - lat; if (at < 0) continue;
                if (at % 32 == 0)
                {
                    const auto p = where (at / sr); const double d = std::max (0.25, std::hypot (p.first, p.second)), side = p.first / d;
                    k = 1.0 - std::exp (-6.2831853 * std::min (sr * 0.45, 18000.0 * std::pow (2.0, (double) close) / (1.0 + 0.6 * std::max (0.0, d - way.nearest))) / sr);
                    lean[0] = 1.0 - 0.6 * std::max (0.0, side); lean[1] = 1.0 + 0.6 * std::min (0.0, side);
                }
                for (int c = 0; c < 2; ++c) { air[c] += k * (out[c] - air[c]); x[(size_t) (at * 2 + c)] = (float) (air[c] * up * lean[c]); }
            }
            return x;
        }

        // What makes it big, laid under the four cards. Epic: the big stage's long ducked tail, and no hit of its own (until 1.26 it also
        // struck a crack and a blast of noise). Bass: its sub, which swells in without a kick, at the moment the sound lands. Then OTT
        static void trailer (dsp::Wave& x, double sr, const Settings& s, double hitAt)
        {
            const float top = dsp::peak (x); if (top <= 1.0e-6f) return;
            const int n = (int) x.size() / 2, from = std::clamp ((int) (hitAt * sr), 0, std::max (0, n - 1));
            for (auto& v : x) v *= 0.5f / top;
            const dsp::Wave dry = s.instrument == iWhoosh ? x : dsp::Wave();      // to keep what is added on the side the pass is on
            std::vector<float> l ((size_t) n), r ((size_t) n), none ((size_t) n, 0.0f);
            for (int i = 0; i < n; ++i) { l[(size_t) i] = x[(size_t) i * 2]; r[(size_t) i] = x[(size_t) i * 2 + 1]; }
            float* ch[8] = { l.data(), r.data(), none.data(), none.data(), none.data(), none.data(), none.data(), none.data() };
            if (s.epic > 0.001f || s.bass > 0.001f)
            {
                cnc::Epic stage; stage.prepare (sr); cnc::Epic::Set e;
                e.sub = s.bass; e.tune = 46; e.drop = 4; e.decay = 1.0f + 1.8f * s.epic; e.grit = 0.45f; e.punch = 0; e.tail = 0.75f * s.epic; e.tailTime = 3.0f + 2.0f * s.epic;
                stage.hit (from, 60, 1.0f); stage.process (ch, e, n);
            }
            if (s.ott > 0.001f) { cnc::Ott o; o.prepare (sr); o.process (ch, 2, s.ott, n); }
            for (int i = 0; i < n; ++i) { x[(size_t) i * 2] = l[(size_t) i]; x[(size_t) i * 2 + 1] = r[(size_t) i]; }
            if (! dry.empty())
            {
                const double k = 1.0 - std::exp (-1.0 / (0.03 * sr)); double el = 0, er = 0;
                for (size_t i = 0; i < (size_t) n * 2; i += 2)
                {
                    el += (dry[i] * dry[i] - el) * k; er += (dry[i + 1] * dry[i + 1] - er) * k;
                    const double most = std::max (el, er) + 1.0e-12;
                    x[i] = dry[i] + (x[i] - dry[i]) * (float) std::sqrt ((el + 1.0e-12) / most); x[i + 1] = dry[i + 1] + (x[i + 1] - dry[i + 1]) * (float) std::sqrt ((er + 1.0e-12) / most);
                }
            }
        }

        static float loudness (const dsp::Wave& x, double sr)      // the loudest 0.4 s, as RMS of the two sides together
        {
            const int n = (int) x.size() / 2, w = (int) (0.4 * sr), hop = (int) (0.05 * sr); double best = 0;
            for (int i = 0; i == 0 || i + w < n; i += hop) { double s = 0; const int e = std::min (n, i + w); for (int k = i; k < e; ++k) { const double m = 0.5 * (x[(size_t) (k * 2)] + x[(size_t) (k * 2 + 1)]); s += m * m; } best = std::max (best, s / std::max (1, w)); }
            return (float) (10.0 * std::log10 (best + 1.0e-12));
        }
        // Warden's true-peak limiter (WardenLimiter.h) over a whole stereo sound, offline and nothing late: 5 ms ahead, 30 ms release,
        // both sides the same gain. The detector reads once; the gain is then run for any drive.
        static constexpr float kCeil = 0.876f;      // -1.15 dB, so what the detector misses still stays under -1 dBTP
        struct Peaks { wdn::LimTimes t; double relC = 0; std::vector<float> at; };
        static Peaks peaks (const dsp::Wave& x, double sr, float most)      // most: the largest drive that will be asked for
        {
            Peaks p; p.t.set (sr, 5.0); p.relC = sk::timeCoef (0.03, sr);
            wdn::TruePeakSinc sinc; sinc.make(); wdn::LimChan h[2]; for (auto& c : h) { c.prepareLim (p.t); c.resetLim (p.t); }
            const int n = (int) x.size() / 2; p.at.resize ((size_t) (n + p.t.ll));
            for (int i = 0; i < n + p.t.ll; ++i) { double m = 0; for (int c = 0; c < 2; ++c) m = std::max (m, sinc.read (h[c], i < n ? x[(size_t) (i * 2 + c)] : 0.0f, kCeil / most)); p.at[(size_t) i] = (float) m; }
            return p;
        }
        static void limited (const dsp::Wave& x, const Peaks& p, float drive, dsp::Wave& y)
        {
            wdn::LimChan lim; lim.prepareLim (p.t); lim.resetLim (p.t); const int n = (int) x.size() / 2; y.resize (x.size());
            for (int i = 0; i < n + p.t.ll; ++i)
            {
                const double pk = (double) p.at[(size_t) i] * drive, g = lim.gain (pk > kCeil ? kCeil / pk : 1.0, i, p.t, p.relC) * drive;
                if (i >= p.t.ll) for (int c = 0; c < 2; ++c) { const size_t at = (size_t) ((i - p.t.ll) * 2 + c); y[at] = std::clamp ((float) (x[at] * g), -kCeil, kCeil); }
            }
        }
        // the ceiling once more, for what did not come through master() or was folded into a loop since. A loop (a to b, b 0: none) is
        // limited with its beginning following its end, so the gain is the same on both sides of the turn. Under the ceiling nothing changes
        static void guard (dsp::Wave& x, double sr, int a, int b)
        {
            const auto run = [sr] (const dsp::Wave& in) { dsp::Wave out; limited (in, peaks (in, sr, 1.0f), 1.0f, out); return out; };
            dsp::Wave z = run (x);
            if (b > a)
            {
                dsp::Wave round (x.begin(), x.begin() + (std::ptrdiff_t) b * 2); round.insert (round.end(), x.begin() + (std::ptrdiff_t) a * 2, x.begin() + (std::ptrdiff_t) std::min (b, a + (int) (0.1 * sr)) * 2);
                const auto y = run (round); std::copy (y.begin(), y.begin() + (std::ptrdiff_t) b * 2, z.begin());
            }
            x = std::move (z);
        }
        static void master (dsp::Wave& x, double sr, float brute, float want)      // saturation, then the true-peak limiter to -1 dB
        {
            const float pk = dsp::peak (x); if (pk <= 1.0e-6f) return;
            const float k = 1.3f * std::pow (2.0f, brute * 4.0f), norm = std::tanh (k);
            for (auto& v : x) v = std::tanh (k * v / pk) / norm;
            const Peaks p = peaks (x, sr, 2.01f); dsp::Wave y;
            for (float drive = 1.0f; drive <= 2.01f; drive += 0.1f)
            {
                limited (x, p, drive, y);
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
            const auto& m = modules::source (src.group, std::clamp (src.item, 0, modules::count (src.group) - 1));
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
