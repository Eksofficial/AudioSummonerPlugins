#pragma once

// Shroom parameter table and presets.
//
// A grid of eight bands by three phases of a hit (Attack, Body, Tail). Every cell has a Gain (dB) and a Squeeze (%).
// Parameter index = (phase * 8 + band) * 2 + (0 gain, 1 squeeze), then the globals.

#include "SkParams.h"
#include <string>
#include <vector>

namespace shr
{
    constexpr int kBands = 8, kPhases = 3, kCells = kBands * kPhases;
    enum Phase { phAttack = 0, phBody, phTail };
    enum Field { fGain = 0, fSqueeze = 1 };

    inline constexpr int cellParam (int phase, int band, int field) { return (phase * kBands + band) * 2 + field; }

    enum Global { pSense = kCells * 2, pAtkLen, pBodyLen, pMix, pMatch, pOutput, pCeiling, kNumParams };

    inline const char* const kPhaseNames[kPhases] = { "Attack", "Body", "Tail" };
    inline const char* const kBandNames[kBands] = { "100", "200", "400", "800", "1.6k", "3.2k", "6.4k", "10k" };
    // band 0 is a low shelf, bands 1 to 6 are bells, band 7 is a high shelf (corner or centre, Hz)
    inline constexpr float kBandHz[kBands] = { 100.0f, 200.0f, 400.0f, 800.0f, 1600.0f, 3200.0f, 6400.0f, 10000.0f };
    // where a cell's gain is the response: the bell centres, and well inside each shelf (a shelf is half its gain at its corner)
    inline constexpr float kTargetHz[kBands] = { 60.0f, 200.0f, 400.0f, 800.0f, 1600.0f, 3200.0f, 6400.0f, 14000.0f };

#define SHROOM_CELL(P, N, B, F) \
        sk::cont (P #B "g", N " " F " Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"), \
        sk::cont (P #B "s", N " " F " Squeeze", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%")
#define SHROOM_PHASE(P, N) \
        SHROOM_CELL (P, N, 0, "100"), SHROOM_CELL (P, N, 1, "200"), SHROOM_CELL (P, N, 2, "400"), SHROOM_CELL (P, N, 3, "800"), \
        SHROOM_CELL (P, N, 4, "1.6k"), SHROOM_CELL (P, N, 5, "3.2k"), SHROOM_CELL (P, N, 6, "6.4k"), SHROOM_CELL (P, N, 7, "10k")

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        SHROOM_PHASE ("at", "Attack"),
        SHROOM_PHASE ("bd", "Body"),
        SHROOM_PHASE ("tl", "Tail"),
        sk::cont   ("sense",   "Sense",         0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("atkLen",  "Attack Length", 1.0f, 40.0f, 0.1f, 8.0f, 1, "ms", 8.0f),
        sk::cont   ("bodyLen", "Body Length",   10.0f, 400.0f, 1.0f, 80.0f, 0, "ms", 80.0f),
        sk::cont   ("mix",     "Mix",           0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("match",   "Match Level",   false),
        sk::cont   ("output",  "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling", "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };
#undef SHROOM_PHASE
#undef SHROOM_CELL

    using Vals = std::vector<std::pair<int, float>>;
    inline void cell (Vals& v, int phase, int band, float gainDb, float squeeze = 0.0f)
    {
        v.push_back ({ cellParam (phase, band, fGain), gainDb });
        if (squeeze != 0.0f) v.push_back ({ cellParam (phase, band, fSqueeze), squeeze });
    }

    inline std::vector<sk::Preset> makePresets()
    {
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, auto build) { Vals v; build (v); ps.push_back ({ name, v }); };

        add ("Shroom", [] (Vals&) {});
        add ("Punch", [] (Vals& v) { cell (v, phAttack, 3, 3); cell (v, phAttack, 4, 4); cell (v, phAttack, 5, 3); cell (v, phTail, 1, -1.5f); cell (v, phTail, 2, -1.5f); });
        add ("Snap", [] (Vals& v) { cell (v, phAttack, 5, 5, -30); cell (v, phAttack, 6, 4, -30); cell (v, phBody, 4, -1.5f); });
        add ("Weight", [] (Vals& v) { cell (v, phBody, 0, 3); cell (v, phBody, 1, 3); cell (v, phTail, 0, -2); cell (v, phAttack, 1, 1.5f); });
        add ("Tame the Tail", [] (Vals& v) { for (int b = 1; b <= 3; ++b) cell (v, phTail, b, -3, 40); });
        add ("Smooth Top", [] (Vals& v) { cell (v, phAttack, 6, -3, 50); cell (v, phAttack, 7, -3, 50); cell (v, phBody, 6, -1.5f, 30); });
        add ("Open Air", [] (Vals& v) { cell (v, phTail, 6, 3); cell (v, phTail, 7, 4); cell (v, phBody, 7, 1.5f); });
        add ("Dry the Room", [] (Vals& v) { for (int b = 1; b <= 6; ++b) cell (v, phTail, b, -2, 30); });
        add ("Glue", [] (Vals& v) { for (int b = 0; b < kBands; ++b) cell (v, phBody, b, 0, 25); });
        add ("Even Out", [] (Vals& v) { for (int b = 2; b <= 5; ++b) cell (v, phTail, b, 0, 60); });
        add ("Boom Control", [] (Vals& v) { cell (v, phAttack, 0, -2, 60); cell (v, phBody, 0, 2); cell (v, phTail, 0, -3, 40); });
        add ("Dialogue Presence", [] (Vals& v) { cell (v, phBody, 4, 2); cell (v, phBody, 5, 2.5f); cell (v, phAttack, 6, -2, 40); cell (v, phTail, 1, -2); cell (v, phTail, 2, -2); });
        add ("Kick Thump", [] (Vals& v) { cell (v, phAttack, 0, 3); cell (v, phAttack, 5, 3); cell (v, phBody, 0, 4); cell (v, phBody, 2, -3); cell (v, phTail, 1, -3); });
        add ("Snare Crack", [] (Vals& v) { cell (v, phAttack, 4, 4); cell (v, phAttack, 5, 5); cell (v, phBody, 2, 2); cell (v, phTail, 3, -2, 30); cell (v, phTail, 6, -1.5f); });
        add ("Footsteps Forward", [] (Vals& v) { cell (v, phAttack, 3, 4); cell (v, phAttack, 4, 4); cell (v, phTail, 2, -3, 40); cell (v, phTail, 3, -3, 40); });
        add ("Soften Everything", [] (Vals& v) { for (int b = 3; b < kBands; ++b) cell (v, phAttack, b, -3, 35); cell (v, phBody, 6, -1.5f); cell (v, phBody, 7, -2); });
        add ("Wide Open", [] (Vals& v) { for (int b = 0; b < kBands; ++b) { cell (v, phAttack, b, 2, -20); cell (v, phTail, b, 0, -25); } });
        add ("Hard Squeeze", [] (Vals& v) { for (int p = 0; p < kPhases; ++p) for (int b = 0; b < kBands; ++b) cell (v, p, b, 0, 80); });
        add ("Bass Body", [] (Vals& v) { cell (v, phBody, 0, 2); cell (v, phBody, 1, 2.5f); cell (v, phAttack, 3, 2); cell (v, phTail, 2, -2, 30); });
        add ("Vocal Air", [] (Vals& v) { cell (v, phBody, 7, 3); cell (v, phBody, 6, 1.5f); cell (v, phAttack, 6, -1.5f, 30); cell (v, phTail, 7, 2); });
        add ("De-Mud", [] (Vals& v) { for (int p = 0; p < kPhases; ++p) cell (v, p, 2, p == phTail ? -4.0f : -3.0f, p == phTail ? 30.0f : 0.0f); });
        add ("Boxy Cut", [] (Vals& v) { for (int p = 0; p < kPhases; ++p) cell (v, p, 3, -3); });
        add ("Hi-Hat Sparkle", [] (Vals& v) { cell (v, phAttack, 6, 3); cell (v, phAttack, 7, 4); cell (v, phTail, 7, -2, 30); });
        add ("Tight Room", [] (Vals& v) { for (int b = 0; b < kBands; ++b) cell (v, phTail, b, -1.5f, 40); });
        add ("Crunchy Foley", [] (Vals& v) { cell (v, phAttack, 4, 3); cell (v, phAttack, 5, 4); cell (v, phBody, 2, -2); cell (v, phTail, 5, -3, 40); });
        add ("Impact Weight", [] (Vals& v) { cell (v, phAttack, 0, 2); cell (v, phAttack, 1, 3); cell (v, phBody, 0, 4); cell (v, phBody, 1, 3); cell (v, phTail, 0, -2, 50); });
        add ("Sword Ring", [] (Vals& v) { cell (v, phAttack, 6, 3); cell (v, phAttack, 7, 3); cell (v, phTail, 6, 2); cell (v, phTail, 7, 2); cell (v, phBody, 3, -1.5f); });
        add ("Door Slam", [] (Vals& v) { cell (v, phAttack, 1, 3); cell (v, phAttack, 5, 3); cell (v, phBody, 0, 3); cell (v, phTail, 3, -3, 30); });
        add ("Gunshot Crack", [] (Vals& v) { cell (v, phAttack, 5, 5); cell (v, phAttack, 6, 4); cell (v, phBody, 3, -2); cell (v, phTail, 1, 2); cell (v, phTail, 6, -2, 40); });
        add ("Warm Tape", [] (Vals& v) { cell (v, phAttack, 7, -2, 20); cell (v, phBody, 1, 1.5f); cell (v, phTail, 7, -3); });
        add ("Radio Voice", [] (Vals& v) { for (int p = 0; p < kPhases; ++p) { cell (v, p, 0, -12); cell (v, p, 1, -8); cell (v, p, 4, 3); cell (v, p, 5, 3); cell (v, p, 6, -6); cell (v, p, 7, -12); } });
        add ("Telephone", [] (Vals& v) { for (int p = 0; p < kPhases; ++p) { cell (v, p, 0, -18); cell (v, p, 1, -12); cell (v, p, 2, -4); cell (v, p, 5, 2); cell (v, p, 6, -10); cell (v, p, 7, -18); } });
        add ("More Attack", [] (Vals& v) { for (int b = 0; b < kBands; ++b) cell (v, phAttack, b, 3, -20); });
        add ("Less Attack", [] (Vals& v) { for (int b = 0; b < kBands; ++b) cell (v, phAttack, b, -3, 40); });
        add ("Sustain Up", [] (Vals& v) { for (int b = 0; b < kBands; ++b) cell (v, phTail, b, 3, 50); });
        add ("Gate the Tail", [] (Vals& v) { for (int b = 0; b < kBands; ++b) cell (v, phTail, b, 0, -80); });
        add ("Bright Hit, Dark Tail", [] (Vals& v) { for (int b = 5; b < kBands; ++b) { cell (v, phAttack, b, 3); cell (v, phTail, b, -4); } });
        add ("Dark Hit, Bright Tail", [] (Vals& v) { for (int b = 5; b < kBands; ++b) { cell (v, phAttack, b, -4); cell (v, phTail, b, 3); } });
        return ps;
    }

    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int p)
    {
        if (p < kCells * 2)
        {
            static thread_local std::string s;
            const int cellIdx = p / 2, phase = cellIdx / kBands, band = cellIdx % kBands;
            const std::string where = std::string (kPhaseNames[phase]) + " " + kBandNames[band] + " Hz";
            if (p % 2 == 0)
                s = "The gain of the " + where + " cell: how much that band is raised or cut during that part of a hit. The Attack row is the first few milliseconds of a hit, Body is what follows, Tail is everything steady and what is left.";
            else
                s = "The squeeze of the " + where + " cell, against that band's own recent level (no threshold to set). Above 0 compresses (the band is held toward its average: 100 % flattens it), below 0 expands (louder moments are made louder and quieter ones quieter).";
            return s.c_str();
        }
        switch (p)
        {
            case pSense: return "How readily a sound counts as a hit. Low: only the hardest. High: even soft knocks. Steady sound is always Tail.";
            case pAtkLen: return "How long the Attack row lasts, from the start of a hit.";
            case pBodyLen: return "How long the Body row lasts, after the attack, before the sound settles into Tail.";
            case pMix: return "Parallel mix: 100 % is the shaped sound, lower brings in the original (time-aligned).";
            case pMatch: return "Keeps the output as loud as the input as you shape it, so you can judge the change and not the loudness.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
