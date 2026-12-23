#pragma once

// The room presets that Hollow and Masonry share (plain C++, no JUCE). Both plugins list exactly these rooms, in this order, with these names, so a
// room picked in one is in the other's list too (they are linked live: SkRoomLink.h). Both list the same names (what one plugin cannot do, a chamber
// in Masonry or a slapback in Hollow, is given as the nearest it can) and each takes the rest of a preset (fade, reflections, occupancy...) from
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
            // 1.25.0 / 1.24.0 (2026-12-22): what were each plugin's own extras, so that the two lists are one
            { "Hall with Chapel", 16, 28, 10, { MatStone, MatStone, MatStone, MatStone }, MatFlagstone, MatStone, 3, 18, 60, 0.5f },
            { "Cave with Back Chamber", 20, 35, 12, { MatStone, MatStone, MatStone, MatStone }, MatEarth, MatStone, 21, 20, 80, 0.4f },
            { "Door Ajar", 10, 8, 3.5f, { MatPlaster, MatPlaster, MatStone, MatPlaster }, MatFlagstone, MatWood, 6, 8, 30, 0.3f },
            { "Full Tavern", 9, 7, 3, { MatWood, MatWood, MatPlaster, MatTapestry }, MatWood, MatWood, 9, 6, 20, 0.3f },
            { "Empty Tavern", 9, 7, 3, { MatWood, MatWood, MatPlaster, MatTapestry }, MatWood, MatWood, 9, 6, 20, 0.3f },
            { "Chapel Behind the Door", 16, 28, 10, { MatStone, MatStone, MatStone, MatStone }, MatFlagstone, MatStone, 3, 18, 60, 0.5f },
            { "Party Next Door", 9, 7, 3, { MatPlaster, MatPlaster, MatPlaster, MatPlaster }, MatCarpet, MatPlaster, 9, 6, 20, 0.3f },
            { "Open Doors, Courtyard", 10, 8, 3.5f, { MatPlaster, MatPlaster, MatStone, MatPlaster }, MatFlagstone, MatWood, 6, 8, 30, 0.3f },
            { "Window on the Canyon", 8, 6, 3, { MatStone, MatStone, MatStone, MatStone }, MatFlagstone, MatWood, 12, 6, 25, 0.3f },
            { "Forest Cabin", 5, 4, 2.6f, { MatWood, MatWood, MatWood, MatWood }, MatWood, MatWood, 2, 2, 10, 0.2f },
            { "Canyon Slap", 36, 60, 20, { MatStone, MatStone, MatStone, MatOpenAir }, MatEarth, MatOpenAir, 1, 0, 80, 0.3f },
            { "Castle Slap", 30.6f, 51, 17.85f, { MatStone, MatStone, MatStone, MatOpenAir }, MatEarth, MatOpenAir, 1, 0, 60, 0.3f },
            { "Street Slap", 18.6f, 31, 10.85f, { MatStone, MatStone, MatStone, MatOpenAir }, MatEarth, MatOpenAir, 1, 0, 40, 0.3f },
            { "Moving Footsteps", 14, 12, 4.5f, { MatStone, MatStone, MatPlaster, MatStone }, MatFlagstone, MatWood, 6, 0, 30, 0.3f },
            { "Flyby", 24, 16, 8, { MatStone, MatStone, MatStone, MatStone }, MatFlagstone, MatOpenAir, 8, 0, 40, 0.3f },
        };
        return v;
    }

    // 2026-12-23: small hard rooms with their own bass resonances on (Bass Modes, SkRoomModes.h). Both plugins list them after "Default Room", so the
    // numbers of the presets before them stay. Every other preset sets Bass Modes to 0.
    struct ModeRoom { RoomPreset room; float bassModes; };
    inline const std::vector<ModeRoom>& modeRooms()
    {
        static const std::vector<ModeRoom> v =
        {
            { { "Shipping Container",       2.4f, 6, 2.5f,  { MatMetal, MatMetal, MatMetal, MatMetal }, MatWood, MatMetal, 51, 2, 10, 0.6f }, 1.3f },
            { { "Boomy Bedroom",            4, 4, 2.6f,     { MatPlaster, MatPlaster, MatPlaster, MatPlaster }, MatCarpet, MatPlaster, 53, 2, 10, 0.2f }, 1.0f },
            { { "Garage, Door Shut",        5.5f, 6, 2.6f,  { MatStone, MatStone, MatStone, MatMetal }, MatFlagstone, MatPlaster, 55, 3, 14, 0.3f }, 1.0f },
            { { "Bunker Room",              4, 5, 2.4f,     { MatVaultedStone, MatVaultedStone, MatVaultedStone, MatVaultedStone }, MatFlagstone, MatVaultedStone, 57, 3, 14, 0.3f }, 1.6f },
        };
        return v;
    }

    // Where the sound and the listener stand in a shared room (2026-12-22: one place for both plugins; each had its own, so the same preset in
    // Hollow and Masonry disagreed about the distance, and Hollow's Natural Level and Auto Timing with it). Most are Masonry's, where they are heard most.
    struct RoomPlace { const char* name; float srcX, srcY, lisX, lisY; };
    inline RoomPlace roomPlace (const RoomPreset& p)
    {
        static const RoomPlace own[] = {
            { "Corridor", 1.5f, 6, 1.5f, 12 },     { "Crypt", 3, 2.5f, 3, 7 },            { "Courtyard", 10, 8, 10, 17 },   { "Tavern", 4.5f, 2.5f, 4.5f, 5 },
            { "Cellar", 2.5f, 1.8f, 2.5f, 4.4f },  { "Throne Room", 10, 5.1f, 10, 25.5f }, { "Cave Mouth", 7, 8, 7, 17 },    { "Wooden Hut", 2.5f, 1.2f, 2.5f, 3 },
            { "Glass Atrium", 8, 4, 8, 11 },       { "Stone Stairwell", 1.8f, 1.2f, 1.8f, 2.4f }, { "Library", 7, 3, 7, 7 }, { "Dungeon Cell", 1.5f, 0.8f, 1.5f, 2.2f },
            { "Chapel", 4, 3, 4, 13 },             { "Ship's Hold", 4, 6, 4, 19 },        { "Bathhouse", 6, 4, 6, 10 },     { "Cathedral", 12, 8, 12, 44 },
            { "Canyon Slap", 18, 2, 18, 3 }, { "Castle Slap", 15.3f, 2, 15.3f, 3 }, { "Street Slap", 9.3f, 2, 9.3f, 3 },
            { "Moving Footsteps", 7, 6, 7, 6 }, { "Flyby", 12, 3, 12, 12 },
            { "Padded Booth", 1.2f, 0.8f, 1.2f, 1.7f }, { "Warehouse", 15, 10, 15, 36 },  { "Marble Bath", 3, 2, 3, 6.5f },
            // (near the walls, where the resonances are strongest)
            { "Shipping Container", 0.7f, 0.8f, 1.6f, 5.2f }, { "Boomy Bedroom", 0.6f, 0.6f, 3.3f, 3.3f }, { "Garage, Door Shut", 0.9f, 0.9f, 4.6f, 5.0f }, { "Bunker Room", 0.6f, 0.7f, 3.3f, 4.2f } };
        for (const auto& o : own) if (std::string (o.name) == p.name) return o;
        return { p.name, p.w * 0.5f, p.d * 0.3f, p.w * 0.5f, p.d * 0.62f };
    }

    // The room part of a preset (size, walls, seed, places), the same in both plugins. Works on either engine's Params.
    template <class P> void setPresetRoom (P& p, const RoomPreset& rp)
    {
        const auto at = roomPlace (rp);
        p.roomW = rp.w; p.roomD = rp.d; p.roomH = rp.h;
        p.srcX = at.srcX; p.srcY = at.srcY; p.srcZ = std::min (1.6f, rp.h); p.lisX = at.lisX; p.lisY = at.lisY; p.lisZ = std::min (1.6f, rp.h);
        for (int k = 0; k < 4; ++k) p.material[k] = rp.walls[k];
        p.material[4] = rp.floor; p.material[5] = rp.ceil;
        p.seed = rp.seed; p.sizeScale = 1.0f;
    }
}
