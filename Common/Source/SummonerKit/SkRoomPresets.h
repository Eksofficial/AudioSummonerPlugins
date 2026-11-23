#pragma once

// The room presets that Hollow and Masonry share (plain C++, no JUCE). Both plugins list exactly these rooms, in this order, with these names, so a
// room picked in one is in the other's list too (they are linked live: SkRoomLink.h). Each plugin adds its own extras after them (Hollow's coupled
// chambers and openings, Masonry's slapbacks and moving sources) and takes the rest of a preset (source and listener places, fade, reflections...) from
// its own earlier presets of the same name, or from defaults.

#include "SkRoom.h"
#include <vector>

namespace sk::room
{
    struct RoomPreset
    {
        const char* name;
        float w, d, h;                 // metres
        int walls[4];                  // W E N S
        int floor, ceil;
        int seed;
        float preDelayMs, onsetMs, axis;
    };

    inline const std::vector<RoomPreset>& roomPresets()
    {
        static const std::vector<RoomPreset> v =
        {
            { "Tavern",            9, 7, 3,      { MatWood, MatWood, MatPlaster, MatTapestry }, MatWood, MatWood, 9, 6, 20, 0.3f },
            { "Stone Hall",        16, 30, 10,   { MatStone, MatStone, MatStone, MatStone }, MatFlagstone, MatStone, 3, 18, 60, 0.5f },
            { "Cathedral",         24, 60, 25,   { MatStone, MatStone, MatStone, MatStone }, MatFlagstone, MatVaultedStone, 5, 30, 90, 0.6f },
            { "Crypt",             6, 10, 3,     { MatVaultedStone, MatVaultedStone, MatVaultedStone, MatVaultedStone }, MatFlagstone, MatVaultedStone, 7, 6, 30, 0.4f },
            { "Cellar",            5, 6, 2.4f,   { MatStone, MatStone, MatStone, MatStone }, MatEarth, MatWood, 13, 4, 15, 0.3f },
            { "Cave",              20, 35, 12,   { MatStone, MatStone, MatStone, MatStone }, MatEarth, MatStone, 21, 20, 80, 0.4f },
            { "Wooden Hut",        5, 4, 2.6f,   { MatWood, MatWood, MatWood, MatWood }, MatWood, MatWood, 2, 2, 10, 0.2f },
            { "Corridor",          3, 22, 3.5f,  { MatStone, MatStone, MatStone, MatStone }, MatFlagstone, MatVaultedStone, 11, 5, 20, 1.0f },
            { "Tower",             5, 5, 24,     { MatStone, MatStone, MatStone, MatStone }, MatFlagstone, MatStone, 4, 10, 40, 0.9f },
            { "Stone Stairwell",   3.5f, 3.5f, 14, { MatStone, MatStone, MatStone, MatStone }, MatFlagstone, MatStone, 8, 5, 25, 0.9f },
            { "Library",           14, 10, 5,    { MatWood, MatWood, MatWood, MatPlaster }, MatCarpet, MatWood, 15, 8, 30, 0.3f },
            { "Dungeon Cell",      3, 3, 2.5f,   { MatStone, MatStone, MatStone, MatMetal }, MatEarth, MatStone, 17, 3, 12, 0.2f },
            { "Throne Room",       20, 34, 12,   { MatStone, MatStone, MatTapestry, MatStone }, MatFlagstone, MatVaultedStone, 19, 22, 70, 0.6f },
            { "Ship's Hold",       8, 26, 4,     { MatWood, MatWood, MatWood, MatWood }, MatWood, MatWood, 23, 6, 25, 0.8f },
            { "Bathhouse",         12, 14, 6,    { MatFlagstone, MatFlagstone, MatStone, MatStone }, MatWater, MatVaultedStone, 27, 12, 45, 0.4f },
            { "Blacksmith Forge",  7, 6, 3.5f,   { MatStone, MatStone, MatStone, MatWood }, MatFlagstone, MatWood, 31, 4, 18, 0.3f },
            { "Inn Common Room",   11, 8, 3.2f,  { MatWood, MatWood, MatPlaster, MatPlaster }, MatWood, MatWood, 33, 6, 22, 0.3f },
            { "Wizard's Study",    6, 5, 3,      { MatWood, MatWood, MatTapestry, MatWood }, MatCarpet, MatPlaster, 35, 3, 14, 0.2f },
            { "Great Hall Feast",  14, 30, 9,    { MatStone, MatStone, MatTapestry, MatStone }, MatFlagstone, MatWood, 37, 16, 50, 0.5f },
            { "Wine Cellar",       4, 12, 2.6f,  { MatStone, MatStone, MatStone, MatWood }, MatEarth, MatVaultedStone, 39, 4, 20, 0.8f },
            { "Armoury",           10, 8, 4,     { MatStone, MatStone, MatMetal, MatStone }, MatFlagstone, MatWood, 41, 8, 28, 0.3f },
            { "Prison Corridor",   2.5f, 28, 3,  { MatStone, MatStone, MatStone, MatStone }, MatEarth, MatVaultedStone, 43, 5, 18, 1.0f },
            { "Sunken Temple",     18, 24, 9,    { MatVaultedStone, MatVaultedStone, MatStone, MatStone }, MatWater, MatVaultedStone, 45, 20, 70, 0.5f },
            { "Watchtower Top",    5, 5, 3,      { MatStone, MatStone, MatStone, MatStone }, MatStone, MatWood, 47, 2, 10, 0.3f },
            { "Hay Barn",          12, 20, 7,    { MatWood, MatWood, MatWood, MatWood }, MatEarth, MatWood, 49, 10, 35, 0.4f },
            { "Courtyard",         20, 24, 12,   { MatStone, MatStone, MatStone, MatStone }, MatFlagstone, MatOpenAir, 4, 0, 40, 0.3f },
            { "Cave Mouth",        14, 22, 8,    { MatStone, MatStone, MatStone, MatOpenAir }, MatEarth, MatStone, 21, 0, 50, 0.4f },
            { "Glass Atrium",      16, 16, 10,   { MatGlass, MatGlass, MatGlass, MatGlass }, MatFlagstone, MatGlass, 5, 0, 30, 0.2f },
            { "Chapel",            8, 18, 9,     { MatStone, MatStone, MatStone, MatStone }, MatFlagstone, MatVaultedStone, 31, 8, 45, 0.5f },
            { "Padded Booth",      2.5f, 2.5f, 2.3f, { MatTapestry, MatTapestry, MatTapestry, MatTapestry }, MatCarpet, MatTapestry, 33, 0, 8, 0.2f },
            { "Warehouse",         30, 50, 9,    { MatMetal, MatMetal, MatMetal, MatMetal }, MatFlagstone, MatMetal, 37, 10, 40, 0.3f },
            { "Marble Bath",       6, 9, 4,      { MatGlass, MatGlass, MatFlagstone, MatFlagstone }, MatFlagstone, MatGlass, 41, 0, 25, 0.3f },
        };
        return v;
    }
}
