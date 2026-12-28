#pragma once

// Deathwatch's controls, presets ("nests") and help. Nine controls for each of the four beetles, then the ones that shape
// the whole nest. Plain C++.

#include "SkParams.h"
#include <vector>

namespace dw
{
    constexpr int kBeetles = 4, kMaxSteps = 32, kFoods = 7;

    // one beetle's block, in this order
    enum BeetleParam { bOn = 0, bFood, bAppetite, bFlurry, bTune, bLoop, bLevel, bSeed, bSeal, bStir, kPerBeetle };
    inline constexpr int beetleParam (int beetle, int which) { return beetle * kPerBeetle + which; }

    enum Param
    {
        pTempo = kBeetles * kPerBeetle, pRun, pStart, pAnswer, pRestless, pSwing, pStray, pPhrase, pOmen,
        pWood, pHollow, pCrypt, pRot, pSpread, pVolume,
        kNumParams
    };

    enum Food { fKnock = 0, fTick, fRasp, fNail, fSawdust, fSigil, fOwn };
    enum Start { startTransport = 0, startNote };

    inline const char* const kFoodNames[] = { "Knock", "Tick", "Rasp", "Coffin nail", "Sawdust", "Your sigil", "Your sound" };
    inline const char* const kStartNames[] = { "With the transport", "On a held note" };
    inline const char* const kPhraseNames[] = { "1", "2", "4", "8" };
    inline const char* const kOmenNames[] = { "Never", "Every 4", "Every 8", "Every 16" };
    inline const char* const kWoodNames[] = { "Oak beam", "Coffin lid", "Floorboard", "Clock case" };
    inline const char* const kBeetleNames[kBeetles] = { "The Elder", "The Watcher", "The Borer", "The Mite" };

    inline constexpr int kPhraseOf[] = { 1, 2, 4, 8 }, kOmenOf[] = { 0, 4, 8, 16 };

    inline sk::ParamInfo hidden (sk::ParamInfo p) { p.automatable = false; return p; }

   #define DW_BEETLE(n, NAME, food, app, flu, lvl, seed) \
        sk::toggle ("on" n, NAME " awake", true), \
        sk::choice ("food" n, NAME " food", kFoodNames, food), \
        sk::cont ("appetite" n, NAME " appetite", 0, 100, 1, app, 0, "%"), \
        sk::cont ("flurry" n, NAME " flurry", 0, 100, 1, flu, 0, "%"), \
        sk::cont ("tune" n, NAME " pitch", -24, 24, 1, 0, 0, "st"), \
        sk::cont ("loop" n, NAME " loop", 5, 32, 1, 16, 0, "steps"), \
        sk::cont ("level" n, NAME " level", 0, 100, 1, lvl, 0, "%"), \
        hidden (sk::cont ("seed" n, NAME " seed", 1, 9999, 1, seed, 0, "")), \
        hidden (sk::toggle ("seal" n, NAME " sealed", false)), \
        hidden (sk::cont ("stir" n, NAME " stirred", 0, 999, 1, 0, 0, ""))

    inline const sk::ParamInfo kParams[kNumParams] = {
        DW_BEETLE ("1", "Elder",   fKnock, 55, 5,  90, 11),
        DW_BEETLE ("2", "Watcher", fTick,  60, 45, 75, 23),
        DW_BEETLE ("3", "Borer",   fRasp,  45, 10, 60, 37),
        DW_BEETLE ("4", "Mite",    fNail,  35, 15, 40, 41),
        sk::cont ("tempo", "Free tempo", 40, 200, 1, 104, 0, "bpm"),
        sk::toggle ("run", "Run", false),
        sk::choice ("start", "Starts", kStartNames, startTransport),
        sk::cont ("answer", "Answer", 0, 100, 1, 35, 0, "%"),
        sk::cont ("restless", "Restless", 0, 100, 1, 25, 0, "%"),
        sk::cont ("swing", "Swing", 0, 100, 1, 20, 0, "%"),
        sk::cont ("stray", "Stray", 0, 100, 1, 8, 0, "%"),
        sk::choice ("phrase", "Phrase", kPhraseNames, 2),
        sk::choice ("omen", "Omen", kOmenNames, 0),
        sk::choice ("wood", "Wood", kWoodNames, 0),
        sk::cont ("hollow", "Hollow", 0, 100, 1, 40, 0, "%"),
        sk::cont ("crypt", "Crypt", 0, 100, 1, 18, 0, "%"),
        sk::cont ("rot", "Rot", 0, 100, 1, 0, 0, "%"),
        sk::cont ("spread", "Spread", 0, 100, 1, 50, 0, "%"),
        sk::cont ("volume", "Volume", -24, 6, 0.1f, 0, 1, "dB"),
    };
   #undef DW_BEETLE

    inline const char* help (int i)
    {
        if (i >= 0 && i < pTempo)
        {
            static const char* const t[kPerBeetle] = {
                "Wake this beetle or keep it still.",
                "What it taps: a built-in sound, the sigil you draw, or your own recording cut into small bites.",
                "How much of its ring it bores. Turning it up adds holes without moving the others.",
                "How often a tap becomes a quick run of taps.",
                "Its pitch, in semitones.",
                "How long its loop is, in 16th steps. Different lengths drift against each other.",
                "Its loudness.",
                "The number its pattern comes from. New brood deals a new one.",
                "A sealed beetle keeps its pattern: New brood, Stir and Restless leave it alone.",
                "How many times it has been stirred: each one moves a single hole." };
            return t[i % kPerBeetle];
        }
        switch (i)
        {
            case pTempo:    return "The tempo when the nest runs without your project.";
            case pRun:      return "Run the nest while your project is stopped.";
            case pStart:    return "Start with the transport, or only while a note is held (the note also moves the pitch, C3 as written).";
            case pAnswer:   return "A beetle repeats what the one above it just tapped, a little later.";
            case pRestless: return "How much each pass of the phrase wanders from the first.";
            case pSwing:    return "Every second step arrives late.";
            case pStray:    return "Taps land a little off the grid, the same way every time.";
            case pPhrase:   return "How many passes before the variations repeat.";
            case pOmen:     return "The last bar of every few falls silent apart from three knocks.";
            case pWood:     return "The timber they live in: it rings at its own notes.";
            case pHollow:   return "How much the timber rings.";
            case pCrypt:    return "The stone room around it.";
            case pRot:      return "Soft wood: taps land wrong, reversed, dull or not at all, and dust falls.";
            case pSpread:   return "How far apart the beetles sit, in stereo or around a surround room.";
            case pVolume:   return "Output level.";
            default:        return "";
        }
    }

    //==========================================================================
    struct Row { int food; float app, flu, tune, loop, lvl, seed; bool on = true; };
    struct NestRow
    {
        const char* name; float tempo, answer, restless, swing, stray; int phrase, omen, wood; float hollow, crypt, rot;
        Row b[kBeetles];
    };

    inline sk::Preset preset (const NestRow& n)
    {
        sk::Preset p { n.name, {} };
        for (int i = 0; i < kBeetles; ++i)
        {
            const Row& b = n.b[i];
            const std::pair<int, float> v[] = { { bOn, b.on ? 1.0f : 0.0f }, { bFood, (float) b.food }, { bAppetite, b.app }, { bFlurry, b.flu },
                                                { bTune, b.tune }, { bLoop, b.loop }, { bLevel, b.lvl }, { bSeed, b.seed }, { bStir, 0.0f } };
            for (auto& kv : v) p.values.push_back ({ beetleParam (i, kv.first), kv.second });
        }
        const std::pair<int, float> g[] = { { pTempo, n.tempo }, { pAnswer, n.answer }, { pRestless, n.restless }, { pSwing, n.swing }, { pStray, n.stray },
                                            { pPhrase, (float) n.phrase }, { pOmen, (float) n.omen }, { pWood, (float) n.wood },
                                            { pHollow, n.hollow }, { pCrypt, n.crypt }, { pRot, n.rot } };
        for (auto& kv : g) p.values.push_back (kv);
        return p;
    }

    inline const std::vector<sk::Preset>& presets()
    {
        // name, tempo, answer, restless, swing, stray, phrase (0..3), omen (0..3), wood, hollow, crypt, rot,
        // then each beetle: food, appetite, flurry, pitch, loop, level, seed
        static const NestRow nests[] = {
            { "Rafters",        104, 35, 25, 20,  8, 2, 0, 0, 40, 18,  0, { { fKnock, 55, 5, 0, 16, 90, 11 },  { fTick, 60, 45, 0, 16, 75, 23 },   { fRasp, 45, 10, 0, 16, 60, 37 },    { fNail, 35, 15, 0, 16, 40, 41 } } },
            { "Sickroom",        72, 50, 30,  0, 22, 2, 1, 0, 60, 55,  0, { { fKnock, 30, 0, -4, 16, 85, 5 },  { fTick, 35, 80, -2, 16, 80, 8 },   { fTick, 30, 60, 7, 12, 40, 13 },    { fSawdust, 25, 0, 0, 16, 30, 21, false } } },
            { "Clock Case",     122, 25, 12,  0,  0, 2, 0, 3, 45, 12,  0, { { fKnock, 40, 0, 7, 16, 50, 61 },  { fTick, 85, 15, 3, 16, 70, 62 },   { fNail, 40, 10, 0, 12, 45, 63 },    { fTick, 45, 35, 12, 14, 45, 64 } } },
            { "Loose Boards",    96, 20, 35, 55, 30, 2, 0, 2, 55, 20,  0, { { fKnock, 60, 10, 2, 16, 90, 71 }, { fTick, 50, 35, -5, 12, 75, 72 },  { fRasp, 55, 20, -5, 11, 60, 73 },   { fSawdust, 50, 20, 0, 7, 45, 74 } } },
            { "Coffin Lid",      88, 60, 20,  0,  8, 2, 2, 1, 75, 35,  0, { { fKnock, 50, 15, -7, 16, 90, 81 },{ fKnock, 30, 20, 5, 16, 55, 82 },  { fRasp, 50, 5, -12, 16, 70, 83 },   { fTick, 35, 70, -7, 16, 55, 84 } } },
            { "Infestation",    136, 55, 65, 10, 12, 3, 0, 0, 30, 15, 40, { { fKnock, 65, 25, 0, 16, 85, 91 }, { fTick, 80, 75, 0, 16, 65, 92 },   { fRasp, 65, 40, 5, 13, 55, 93 },    { fSigil, 55, 45, 0, 16, 45, 94 } } },
            { "Floor at Night",  84, 20, 15, 30, 18, 2, 0, 2, 50, 30,  0, { { fKnock, 30, 0, -2, 16, 80, 101 },{ fTick, 35, 30, -3, 16, 65, 102 }, { fRasp, 35, 0, -4, 16, 50, 103 },   { fSawdust, 30, 10, 0, 16, 35, 104 } } },
            { "Pendulum",        60,  0,  0,  0,  0, 0, 0, 3, 55, 25,  0, { { fKnock, 25, 0, 12, 16, 70, 111 },{ fTick, 45, 0, 0, 16, 70, 112 },   { fNail, 15, 0, -5, 16, 35, 113 },   { fTick, 40, 0, 7, 8, 35, 114 } } },
            { "Old House",      100, 45, 40, 15, 14, 3, 0, 0, 45, 28,  6, { { fKnock, 45, 10, 0, 16, 85, 121 },{ fTick, 45, 55, 0, 15, 70, 122 },  { fRasp, 45, 15, 0, 14, 55, 123 },   { fSawdust, 40, 20, 0, 13, 40, 124 } } },
            { "Iron Nails",     128, 30, 20,  0,  0, 2, 0, 3, 50, 22,  0, { { fKnock, 45, 0, 0, 16, 70, 131 }, { fNail, 60, 20, -12, 16, 60, 132 },{ fNail, 40, 30, -5, 16, 45, 133 },  { fNail, 55, 15, 7, 16, 35, 134 } } },
            { "Woodworm",       112, 40, 30,  0, 20, 2, 0, 2, 35, 10, 12, { { fRasp, 40, 0, -10, 16, 85, 141 },{ fRasp, 55, 25, 0, 16, 60, 142 },  { fSawdust, 65, 30, 0, 12, 55, 143 },{ fRasp, 45, 35, 12, 9, 40, 144 } } },
            { "Three Knocks",    80, 25, 10,  0,  4, 2, 1, 1, 70, 45,  0, { { fKnock, 25, 0, -5, 16, 100, 151 },{ fTick, 25, 50, 0, 16, 60, 152 },  { fRasp, 20, 0, -8, 16, 45, 153 },   { fNail, 10, 0, -12, 16, 30, 154 } } },
            { "Rain of Frass",   90, 35, 55,  0, 45, 3, 0, 2, 30, 40,  8, { { fSawdust, 45, 30, -12, 16, 70, 161 },{ fSawdust, 70, 40, 0, 16, 65, 162 },{ fSawdust, 55, 20, 7, 12, 55, 163 },{ fTick, 30, 20, 5, 16, 40, 164 } } },
            { "Vigil",           66, 70, 20,  0, 10, 2, 2, 0, 65, 70,  0, { { fKnock, 20, 0, -3, 16, 85, 171 },{ fKnock, 20, 0, 4, 16, 55, 172 },  { fTick, 20, 85, 0, 16, 55, 173 },   { fNail, 15, 0, -7, 32, 35, 174 } } },
            { "Marching Order", 118, 15,  8,  0,  0, 2, 0, 0, 30, 12,  0, { { fKnock, 50, 0, 0, 16, 95, 181 }, { fTick, 70, 10, 0, 16, 70, 182 },  { fRasp, 25, 0, 0, 16, 55, 183 },    { fTick, 30, 0, 9, 16, 40, 184 } } },
            { "Five and Seven", 110, 30, 25,  0,  6, 2, 0, 3, 45, 20,  0, { { fKnock, 50, 0, 0, 16, 90, 191 }, { fTick, 60, 20, 0, 7, 70, 192 },   { fRasp, 55, 10, 0, 5, 50, 193 },    { fNail, 45, 10, 0, 11, 40, 194 } } },
            { "Loosened Lid",    94, 45, 45, 40, 20, 3, 0, 1, 80, 30,  5, { { fKnock, 55, 20, -9, 16, 90, 201 },{ fTick, 45, 50, -12, 16, 70, 202 },{ fRasp, 50, 20, -17, 12, 60, 203 },{ fSawdust, 35, 0, -5, 16, 40, 204 } } },
            { "Scratching",     140, 25, 40,  0, 10, 2, 0, 0, 25,  8,  0, { { fKnock, 35, 0, 3, 16, 75, 211 }, { fRasp, 70, 35, 7, 16, 65, 212 },  { fRasp, 55, 45, 14, 12, 50, 213 },  { fSawdust, 60, 30, 0, 16, 40, 214 } } },
            { "Sigil Nest",     108, 40, 30, 15,  8, 2, 0, 0, 40, 25,  0, { { fKnock, 45, 5, 0, 16, 90, 221 }, { fSigil, 55, 30, 0, 16, 60, 222 }, { fSigil, 35, 10, -12, 16, 55, 223 },{ fSigil, 50, 20, 12, 12, 35, 224 } } },
            { "Attic in Summer",132, 50, 35, 10, 10, 2, 0, 2, 35, 15,  0, { { fKnock, 55, 15, 2, 16, 80, 231 }, { fTick, 75, 40, 5, 16, 65, 232 }, { fSawdust, 45, 30, 0, 16, 45, 233 },{ fNail, 60, 30, 5, 16, 35, 234 } } },
            { "Hollow Beam",     92, 30, 20, 25, 12, 2, 0, 0, 90, 45,  0, { { fKnock, 40, 10, -12, 16, 90, 241 },{ fKnock, 35, 30, 7, 16, 60, 242 },{ fTick, 30, 25, -7, 16, 55, 243 },  { fNail, 20, 0, -5, 16, 35, 244 } } },
            { "Dry Rot",        102, 30, 50,  5, 25, 3, 0, 2, 40, 18, 75, { { fKnock, 55, 15, 0, 16, 85, 251 }, { fTick, 60, 40, 0, 16, 70, 252 }, { fRasp, 50, 20, 0, 13, 55, 253 },   { fSawdust, 45, 20, 0, 16, 45, 254 } } },
            { "Lone Watcher",    76,  0, 20,  0, 15, 2, 0, 0, 50, 40,  0, { { fKnock, 0, 0, 0, 16, 90, 261, false },{ fTick, 30, 90, 0, 16, 90, 262 },{ fRasp, 0, 0, 0, 16, 60, 263, false },{ fNail, 0, 0, 0, 16, 40, 264, false } } },
            { "Last Night",      70, 65, 45,  0, 20, 3, 1, 1, 70, 65, 15, { { fKnock, 35, 10, -12, 16, 95, 271 },{ fTick, 40, 75, -5, 16, 70, 272 },{ fRasp, 35, 15, -19, 14, 60, 273 },  { fNail, 25, 20, -17, 12, 30, 274 } } },
        };
        static const std::vector<sk::Preset> list = []
        {
            std::vector<sk::Preset> v;
            for (auto& n : nests) v.push_back (preset (n));
            return v;
        }();
        return list;
    }
}
