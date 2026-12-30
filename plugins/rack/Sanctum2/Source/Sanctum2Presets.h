#pragma once

// Sanctum 2's presets: "Category, Name" (the menu has a list for each category). A preset sets the dials, the card behind each and a
// few of the cards' own knobs; Same Loudness, Changes, Input, Output and What It Is stay as you have them.

#include "Sanctum2Params.h"

namespace snc
{
    struct Six { float weight, bite, punch, dirt, close, space; };   // the dials
    struct Who { int weight, bite, punch, dirt, close, space; };     // the card behind each, by its place in cardsOf()
    inline sk::Preset made (const char* name, Six d, Who w = { 0, 0, 0, 0, 0, 0 }, std::vector<std::pair<int, float>> more = {})
    {
        std::vector<std::pair<int, float>> v = { { pDial0, d.weight }, { pDial1, d.bite }, { pDial2, d.punch }, { pDial3, d.dirt }, { pDial4, d.close }, { pDial5, d.space },
                                                 { pCard0, (float) w.weight }, { pCard1, (float) w.bite }, { pCard2, (float) w.punch }, { pCard3, (float) w.dirt }, { pCard4, (float) w.close }, { pCard5, (float) w.space } };
        for (auto& m : more) v.push_back (m);
        return { name, v };
    }

    // a mover for a preset: its settings, then up to four knobs and how far
    struct Mover { int kind, shape, sync; float rate, rise, fall; std::vector<std::pair<int, float>> on; std::vector<float> line; };
    inline sk::Preset moved (sk::Preset p, std::vector<Mover> ms)
    {
        for (int s = 0; s < (int) ms.size(); ++s)
        {
            const auto& m = ms[(size_t) s];
            auto put = [&p, s] (int k, float v) { p.values.push_back ({ moveParam (s, k), v }); };
            put (mvKind, (float) m.kind); put (mvShape, (float) m.shape); put (mvSync, (float) m.sync); put (mvRate, m.rate); put (mvRise, m.rise); put (mvFall, m.fall);
            for (int r = 0; r < (int) m.on.size(); ++r) { put (mvTo0 + r, (float) (m.on[(size_t) r].first + 1)); put (mvAmt0 + r, m.on[(size_t) r].second); }
            for (int i = 0; i < (int) m.line.size(); ++i) put (mvPt0 + i, m.line[(size_t) i]);
        }
        return p;
    }

    inline const std::vector<sk::Preset>& presets()
    {
        enum { undertow, gilding }; enum { litany, veil, hush, absolve }; enum { strike, vigil, covenant };
        enum { brand, scroll, shear }; enum { shackle, flagellant, binding }; enum { apse, echoes, choir, wings, pilgrim };
        static const std::vector<sk::Preset> p =
        {
            { "Start, Untouched", {} },
            // ---- Voice
            made ("Voice, Close and Clear",     { 12, 26, 0, 0, 42, 0 }),
            made ("Voice, Trailer Narrator",    { 55, 18, 0, 14, 68, 0 }, { undertow, litany, strike, brand, binding, apse }, { { brType, 1 } }),
            made ("Voice, Whisper at the Ear",  { 22, 34, -20, 0, 85, 0 }, { gilding, litany, strike, brand, shackle, apse }),
            made ("Voice, Take the Edge Off",   { 8, -42, -12, 0, 20, 0 }, { undertow, hush, strike, brand, shackle, apse }),
            made ("Voice, Radio",               { -70, 58, 0, 48, 60, 0 }, { undertow, veil, strike, brand, binding, apse }),
            made ("Voice, Broken Walkie",       { -85, 72, 20, 74, 70, 0 }, { undertow, veil, strike, shear, flagellant, apse }),
            made ("Voice, Across the Hall",     { -10, -18, 0, 0, 0, 58 }, { undertow, litany, strike, brand, shackle, pilgrim }),
            made ("Voice, Sermon",              { 30, 16, 0, 8, 45, 46 }, { undertow, litany, strike, brand, shackle, apse }),
            made ("Voice, Many of Me",          { 10, 12, 0, 0, 30, 70 }, { undertow, litany, strike, brand, shackle, choir }),
            // ---- Creature
            made ("Creature, Bigger Chest",     { 78, -10, 0, 22, 40, 0 }, { undertow, litany, strike, brand, shackle, apse }, { { unTune, 62 } }),
            made ("Creature, Teeth",            { 20, 62, 35, 42, 45, 0 }, { undertow, litany, strike, brand, flagellant, apse }),
            made ("Creature, Demon",            { 70, 20, 0, 66, 60, 38 }, { undertow, litany, strike, brand, flagellant, choir }, { { brType, 5 } }),
            made ("Creature, In the Cave",      { 48, -22, 0, 20, 30, 64 }, { undertow, veil, strike, brand, shackle, apse }, { { rvRoom, 4 } }),
            made ("Creature, Small and Mean",   { -72, 66, 30, 36, 50, 0 }, { gilding, litany, strike, brand, binding, apse }),
            made ("Creature, Behind the Door",  { 40, -66, -30, 0, 20, 34 }, { undertow, veil, strike, brand, shackle, pilgrim }),
            // ---- Hit
            made ("Hit, Harder",                { 34, 20, 62, 12, 0, 0 }),
            made ("Hit, Trailer Slam",          { 82, 24, 58, 40, 35, 44 }, { undertow, litany, strike, brand, binding, apse }, { { unTune, 55 } }),
            made ("Hit, Dry and Short",         { 10, 12, 76, 0, 0, 0 }, { undertow, litany, vigil, brand, shackle, apse }),
            made ("Hit, Metal Edge",            { -12, 70, 48, 34, 20, 0 }, { undertow, litany, strike, shear, shackle, apse }),
            made ("Hit, Crushed",               { 40, 10, 20, 82, 70, 0 }, { undertow, litany, covenant, shear, flagellant, apse }),
            made ("Hit, Soft Landing",          { 30, -48, -62, 0, 0, 18 }, { gilding, veil, strike, brand, shackle, apse }),
            made ("Hit, Down the Valley",       { 45, -20, 20, 0, 0, 82 }, { undertow, litany, strike, brand, shackle, echoes }, { { ecTime, 460 } }),
            made ("Hit, Drum Bus",              { 28, 22, 46, 18, 30, 0 }, { undertow, litany, covenant, brand, binding, apse }, { { brType, 2 } }),
            // ---- Steps
            made ("Steps, Every Grain",         { -10, 38, 20, 0, 72, 0 }),
            made ("Steps, Heavy Boots",         { 74, 8, 44, 14, 30, 0 }, { undertow, litany, strike, brand, shackle, apse }, { { unTune, 95 } }),
            made ("Steps, Light and Quick",     { -66, 30, 40, 0, 20, 0 }, { gilding, litany, vigil, brand, shackle, apse }),
            made ("Steps, Empty Church",        { 12, 6, 0, 0, 15, 66 }, { undertow, litany, strike, brand, shackle, apse }),
            made ("Steps, Next Room",           { 25, -58, -15, 0, 0, 40 }, { undertow, veil, strike, brand, shackle, pilgrim }),
            // ---- Bed
            made ("Bed, Wide and Still",        { 0, -14, -40, 0, 10, 74 }, { undertow, litany, strike, brand, shackle, wings }),
            made ("Bed, Out of the Way",        { -45, -34, -30, 0, 0, 20 }, { undertow, absolve, strike, brand, shackle, pilgrim }),
            made ("Bed, Old Film",              { -30, -20, 0, 62, 25, 0 }, { undertow, litany, strike, scroll, shackle, apse }),
            made ("Bed, Dread",                 { 72, -52, -30, 20, 0, 60 }, { undertow, veil, strike, brand, shackle, apse }, { { rvRoom, 4 }, { rvSeance, 50 } }),
            made ("Bed, Harsh Weather",         { 20, 58, 0, 38, 50, 25 }, { undertow, absolve, strike, brand, flagellant, wings }),
            // ---- Music
            made ("Music, A Little of Each",    { 18, 14, 14, 8, 16, 10 }, { gilding, litany, covenant, brand, binding, wings }, { { brType, 0 } }),
            made ("Music, Warm and Round",      { 38, -28, -8, 16, 15, 0 }, { gilding, litany, strike, brand, shackle, apse }, { { brType, 1 } }),
            made ("Music, Loud and Forward",    { 26, 28, 24, 18, 48, 0 }, { gilding, litany, covenant, brand, binding, apse }, { { brType, 2 }, { pLimit, 1 }, { seGain, 5 } }),
            made ("Music, Worn Cassette",       { 10, -30, 0, 74, 25, 0 }, { gilding, litany, strike, scroll, shackle, apse }),
            made ("Music, Wide Open",           { 10, 24, 0, 0, 0, 78 }, { gilding, litany, strike, brand, shackle, wings }),
            made ("Music, Ghost of a Song",     { -40, -44, -50, 30, 0, 78 }, { undertow, veil, strike, scroll, shackle, apse }),
            // ---- Movement
            moved (made ("Movement, Rage Follows the Voice", { 40, 15, 0, 5, 45, 0 }, { undertow, litany, strike, brand, flagellant, apse }), { { kFollow, 0, 0, 1, 25, 300, { { pDial3, 70 }, { pDial1, 30 } }, {} } }),
            moved (made ("Movement, Breathing Beast",   { 30, -20, -10, 15, 30, 20 }, { undertow, veil, strike, brand, shackle, apse }), { { kWave, shSine, 0, 0.25f, 8, 200, { { pDial0, 45 }, { pDial1, -35 } }, {} } }),
            moved (made ("Movement, Tail Between Hits", { 25, 10, 35, 0, 0, 65 }), { { kFollow, 0, 0, 1, 2, 350, { { pDial5, -55 } }, {} } }),
            moved (made ("Movement, Turning Radio",     { -50, 55, 0, 45, 45, 0 }, { undertow, veil, strike, brand, binding, apse }), { { kWave, shRandom, 0, 1.4f, 8, 200, { { pDial1, 50 }, { pDial3, 30 } }, {} } }),
            moved (made ("Movement, Stepped Grit",      { 20, 20, 30, 20, 20, 0 }), { { kDraw, shSquare, 4, 1, 8, 200, { { pDial3, 75 }, { pDial1, 30 } }, { 100, 0, 30, 0, 70, 0, 100, 20, 0, 50, 0, 90, 30, 0, 60, 100 } } }),
            moved (made ("Movement, Slow Tide",         { 0, 0, -20, 0, 0, 40 }, { undertow, veil, strike, brand, shackle, apse }), { { kWave, shTriangle, 0, 0.08f, 8, 200, { { pDial1, -80 }, { pDial5, 60 } }, {} } }),
            // ---- Ruin
            made ("Ruin, Everything at Once",   { 80, 60, 60, 80, 80, 60 }),
            made ("Ruin, Shattered Glass",      { -40, 70, 40, 90, 40, 20 }, { undertow, veil, strike, shear, shackle, apse }),
            made ("Ruin, Drowned",              { 60, -90, -50, 40, 0, 70 }, { undertow, veil, strike, scroll, shackle, choir }),
        };
        return p;
    }
}
