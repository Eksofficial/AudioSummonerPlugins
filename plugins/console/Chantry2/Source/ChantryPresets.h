#pragma once

// Chantry 2's presets, by use: M music, P voice and post, G game. Output is set so each stays near the level of what goes in
// (tests/t_presets.cpp measures it).

#include "ChantryParams.h"
#include <string>
#include <utility>
#include <vector>

namespace chy
{
    namespace pre
    {
        struct Fx1 { int fx; float amt, a, b; int move = mStill; float moveAmt = 50.0f; };
        struct Rest { float duck = 0.0f; int key = 0, scale = 0, breath = 3; float out = 0.0f; };
        inline sk::Preset make (const char* name, std::vector<Fx1> row, Rest g = {})
        {
            sk::Preset p { name, {} };
            for (int k = 0; k < kPlaces; ++k)
            {
                p.values.push_back ({ pPlace0 + k, k < (int) row.size() ? (float) (row[(size_t) k].fx + 1) : 0.0f });
                if (k >= (int) row.size()) continue;
                const auto& e = row[(size_t) k];
                p.values.push_back ({ fxParam (e.fx, oAmount), e.amt }); p.values.push_back ({ fxParam (e.fx, oA), e.a }); p.values.push_back ({ fxParam (e.fx, oB), e.b });
                p.values.push_back ({ fxParam (e.fx, oMove), (float) e.move }); p.values.push_back ({ fxParam (e.fx, oMoveAmt), e.moveAmt });
            }
            p.values.push_back ({ pDuck, g.duck }); p.values.push_back ({ pKey, (float) g.key }); p.values.push_back ({ pScale, (float) g.scale });
            p.values.push_back ({ pBreath, (float) g.breath }); p.values.push_back ({ pOutput, g.out });
            return p;
        }
        struct Entry { char use; sk::Preset p; };
        inline const std::vector<Entry>& all()
        {
            // choices: Echo Time 0 1/16, 1 1/8T, 2 1/8, 3 1/4T, 4 1/8., 5 1/4, 6 1/2T, 7 1/4., 8 1/2; Stutter Rate 0 1/4, 1 1/8, 2 1/8T, 3 1/16, 4 1/16T, 5 1/32;
            // Body 0 Bell, 1 Chamber, 2 Strings; Kind 0 low, 1 high, 2 band; Scale 0 minor, 1 major, 2 dorian, 3 fifths, 4 whole tone, 5 chromatic
            static const std::vector<Entry> t = {
                { '-', { "Default", {} } },
                // music
                { 'M', make ("Evensong",            { { fChoir, 60, 8, 45 }, { fShimmer, 42, 6.0f, 60 } }, { 0, 0, 1 }) },
                { 'M', make ("Wide Choir",          { { fChoir, 85, 8, 0 }, { fReverb, 25, 1.8f, 35 } }) },
                { 'M', make ("Dub Cloister",        { { fDirt, 38, 3200, 30 }, { fEcho, 68, 4, 68 }, { fFilter, 42, 1600, 0, mBreathes, 60 }, { fReverb, 30, 3.0f, 60 } }, { 25, 0, 0, 4 }) },
                { 'M', make ("Jet Nave",            { { fSweep, 90, 0.12f, 75 }, { fReverb, 34, 2.6f, 35 } }) },
                { 'M', make ("Bowed Halo",          { { fStrings, 72, 5.0f, 2 }, { fShimmer, 48, 8.0f, 50 } }, { 0, 9, 0 }) },
                { 'M', make ("Bell Garden",         { { fStrings, 75, 6.0f, 0 }, { fEcho, 40, 4, 45 }, { fReverb, 28, 4.0f, 30 } }, { 0, 0, 3 }) },
                { 'M', make ("Broken Hymn",         { { fStutter, 62, 3, 0, mAnswers, 40 }, { fChoir, 50, 6, 30 }, { fReverb, 45, 4.5f, 45 } }) },
                { 'M', make ("Slow Tide",           { { fFilter, 65, 420, 0, mBreathes, 80 }, { fChoir, 55, 7, 0 }, { fReverb, 40, 5.0f, 40 } }, { 0, 0, 0, 4 }) },
                { 'M', make ("Grain Organ",         { { fGrains, 78, 180, 12 }, { fStrings, 45, 3.5f, 2 }, { fReverb, 35, 4.0f, 40 } }, { 0, 0, 3 }) },
                { 'M', make ("Torn Vestments",      { { fDirt, 75, 7500, 65 }, { fSweep, 48, 0.4f, -60 }, { fEcho, 28, 2, 35 } }, { 0, 0, 0, 3, -1.5f }) },
                { 'M', make ("Quiet Gold",          { { fChoir, 30, 5, 0 }, { fShimmer, 24, 3.5f, 35 } }, { 20, 0, 1 }) },
                { 'M', make ("Triplet Procession",  { { fEcho, 60, 3, 55 }, { fSweep, 45, 0.2f, 45 }, { fReverb, 28, 2.5f, 40 } }) },
                // voice and post
                { 'P', make ("Voice, Close Halo",   { { fChoir, 42, 4, 0 }, { fReverb, 40, 1.6f, 45 } }, { 45 }) },
                { 'P', make ("Voice of the Relic",  { { fDirt, 32, 4500, 25 }, { fChoir, 58, 6, 55 }, { fReverb, 46, 5.5f, 55 } }, { 45 }) },
                { 'P', make ("Possessed",           { { fGrains, 58, 110, -12 }, { fDirt, 45, 3500, 45, mFollows, 50 }, { fReverb, 34, 2.8f, 65 } }, { 20 }) },
                { 'P', make ("Many Mouths",         { { fChoir, 90, 8, 80 }, { fEcho, 26, 0, 35 }, { fReverb, 30, 2.4f, 55 } }, { 0, 0, 0, 3, 3.5f }) },
                { 'P', make ("Broken Radio",        { { fFilter, 82, 1500, 2 }, { fDirt, 58, 5000, 55 }, { fStutter, 34, 5, 0, mFollows, 70 } }) },
                { 'P', make ("Telephone",           { { fFilter, 74, 1300, 2 }, { fDirt, 28, 4200, 20 } }) },
                { 'P', make ("Next Room",           { { fFilter, 76, 480, 0 }, { fReverb, 24, 0.7f, 70 } }, { 0, 0, 0, 3, -1.0f }) },
                { 'P', make ("Memory",              { { fFilter, 45, 900, 1 }, { fShimmer, 52, 7.0f, 45 }, { fEcho, 36, 7, 50 } }, { 40 }) },
                { 'P', make ("Drone Bed",           { { fGrains, 85, 320, -12 }, { fStrings, 58, 7.5f, 1 }, { fFilter, 48, 1400, 0, mBreathes, 60 }, { fReverb, 55, 12.0f, 60 } }, { 0, 2, 3, 5, -3.0f }) },
                { 'P', make ("Time Slips",          { { fStutter, 74, 1, -2 }, { fSweep, 52, 0.08f, 65 }, { fReverb, 40, 3.5f, 50 } }) },
                // game
                { 'G', make ("Spell, Holy",         { { fStrings, 62, 4.0f, 0 }, { fShimmer, 66, 4.5f, 85 } }, { 0, 0, 1 }) },
                { 'G', make ("Spell, Void",         { { fGrains, 66, 130, -12 }, { fSweep, 70, 0.3f, -70 }, { fReverb, 56, 5.0f, 75 } }) },
                { 'G', make ("Spell, Lightning",    { { fStutter, 70, 5, 5 }, { fDirt, 62, 12000, 60 }, { fEcho, 34, 0, 40 } }) },
                { 'G', make ("Rune Hit",            { { fStrings, 80, 1.8f, 0 }, { fEcho, 32, 0, 30 }, { fReverb, 30, 2.0f, 25 } }, { 30, 0, 4 }) },
                { 'G', make ("Reality Tear",        { { fStutter, 58, 4, -5 }, { fGrains, 62, 60, 7 }, { fSweep, 80, 0.5f, 85 }, { fReverb, 36, 3.0f, 30 } }, { 0, 0, 0, 3, -1.7f }) },
                { 'G', make ("Ghost Passing",       { { fSweep, 60, 0.18f, 50 }, { fChoir, 66, 7, 70 }, { fShimmer, 50, 5.0f, 40, mBreathes, 45 } }, { 0, 0, 0, 3, 1.2f }) },
                { 'G', make ("Underwater",          { { fFilter, 80, 380, 0 }, { fSweep, 40, 0.15f, 30 }, { fReverb, 32, 1.8f, 85 } }, { 0, 0, 0, 3, 1.0f }) },
                { 'G', make ("Menu Haze",           { { fFilter, 50, 700, 0 }, { fChoir, 45, 6, 0 }, { fShimmer, 46, 9.0f, 55 } }) },
                { 'G', make ("Boss Shadow",         { { fDirt, 52, 2600, 50 }, { fStrings, 55, 5.0f, 1, mFollows, 40 }, { fReverb, 48, 6.0f, 70 } }, { 25, 2, 0 }) },
                { 'G', make ("Swarm",               { { fGrains, 88, 35, 5 }, { fChoir, 70, 8, 0 }, { fSweep, 35, 1.2f, 50 } }) },
                { 'G', make ("Ruined Chapel",       { { fReverb, 74, 7.0f, 45 }, { fEcho, 30, 4, 40, mAnswers, 50 }, { fFilter, 35, 2600, 0 } }, { 0, 0, 0, 3, -2.0f }) },
            };
            return t;
        }
    }
    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> t = [] { std::vector<sk::Preset> o; for (const auto& e : pre::all()) o.push_back (e.p); return o; }(); return t; }
    inline const char* presetGroups() { static const std::string t = [] { std::string o; for (const auto& e : pre::all()) o += e.use; return o; }(); return t.c_str(); }
}
