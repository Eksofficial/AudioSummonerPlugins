#pragma once

// Twenty-four songs for the five machines (plain C++). Each part: a built-in preset found by its name and four patterns, A verse, B fuller,
// C break, D fill. A pattern is its rows with '/' between them; the first row sets the length. A letter for each step: . none, O hard, o middle,
// - soft, c chance 50, C chance 75, r twice, t three times, h slide, m a mark; Palisade also s S slap, u U mute, b B bass.
// A bar of 12 or 24 letters is in eighth-note triplets, three to a beat (12/8); any other is in sixteenths.
// The tuned machines (Deadfall, Springald) take a second row: the note of each step, a row of the scale (0 to 9, a to e).
// Each machine writes its part through Traits::playSong (its XxxRoll.h). Test: tests/roll_test.cpp songs.

#include "SkRoll.h"

namespace sk { namespace songs
{
    struct Part { const char* preset; const char* bar[4]; };
    struct Song { const char* name; int bpm, key, mode, swing; const char* order; Part part[5]; };   // parts: Deadfall, Caltrop, Springald, Testudo, Palisade
    constexpr int kSongs = 24, kMedieval = 16;   // (the songs from kMedieval on have a heading of their own in the menu; only ever add at the end)
    inline const Song& song (int i)
    {
        static const Song s[kSongs] = {
            { "Crypt Procession", 84, 2, 1, 0, "AABACCBD", {
                { "War drum", { "O.......o......./0.......0", "O.......O.....o./0.......0.....1", "O.....o.........", "O...O...O.o.OOOO" } },
                { "War snare", { "....o.......o.../", "....O.......O.../..-...-...-...-.", "........o......./..-.....-.....-.", "....O.......Oooo/....-.......-.-./............rr.." } },
                { "Cold chapel", { "O.......o......./0.......4", "O.....o.O...o.../0.....4.1...0", "O.............../7", "O...o...O.o.O.o./0...1...3.4.5.7" } },
                { "War toms", { "............o...", "....o.......o.../..............o.", "O.............../......o.......o./........o.......", "..../O.o.O.o./........o.o./............oooo" } },
                { "Night council", { "..o.......o...../......o.......o.", "..o...o...o...o./....o.......o.../O.......o.......", "......o.......o./..o.......o.....", "..o.o...o.o.ooro/O...O...O...O.O." } },
            } },
            { "Black Banner", 140, 5, 2, 0, "AAABAACD", {
                { "Sliding 808", { "O......o..O...../0......0..5", "O......o..O..h../0......0..5..4", "O.........o...../0.........2", "O..h..o.O..h.oOo/0..3..4.0..5.467" } },
                { "Trap roll", { "........O......./o.o.o.o.o.o.o.o.", "........O......./o.o.o.r.o.o.o.t./..............c.", "........O......./o...o...o...o...", "........O....c.o/o.o.r.r.t.t.t.t./............rrtt" } },
                { "Iron bass", { "O......o..o...../0......0..5", "O......o..o..o../0......0..5..6", "O.............../0", "O.....o.o..o.o.o/0.....2.3..4.5.6" } },
                { "Tight clap", { "........O.......", "........O......./.............o..", "................/........O......./..o.........", "........O.....Oo/............o.o." } },
                { "Tabla pair", { "..o.....-.o...../", "..o..-..o.o..-../.......o.......o", "....-.......-...", "o.o.o.o.OOoorrrr" } },
            } },
            { "Foundry Shift", 112, 4, 0, 0, "AABBACBD", {
                { "Warehouse door", { "O...O...O...O.../", "O...O...O...O..o", "O.......O.......", "O...O...O.O.OOOO" } },
                { "Marching iron", { "....O.......O.../o.oo.ooo.oo.ooo.", "....O.......O..o/o.oooooo.oooo.oo", "................/o...o...o...o...", "....O...O...O.OO/oooooooooooo..../........oorrrrtt" } },
                { "Saw pit", { "..o...o...o...o./..0...0...0...0", "..o...o...o..oo./..0...0...1..34", "O.............../0", "O.o.O.o.O.o.OOOO/0.1.0.1.3.3.4567" } },
                { "Scrap iron", { "..............o.", "....o.......o.../..............o./......-.........", "O.............../......o.......o.", "O.......O......./..o.o...o.o./............OOOO" } },
                { "Forge row", { "..o..o.....o..o./......o.......o.", "..o..o..o..o..o./..-...-...-...-./....o.......o...", "o.......o......./............o.o.", "o.o.o.o.o.o.oooo/....O.......O.OO" } },
            } },
            { "Road to the Breach", 96, 7, 0, 0, "ABABCCBD", {
                { "War drum", { "O.......O......./0.......4", "O...o...O...o.../0...4...0...4", "O..............o", "O.o.O.o.OOOOOOOO" } },
                { "War snare", { "....o..o....o.oo/", "O.o.O.ooO.o.Oooo/....o.......o...", "....-..-....-.--", "OoooOoooOOOOrrrr/o...o...o...o.../............o.o." } },
                { "Far horns", { "O.......o......./0.......4", "O.......O...o.../0.......3...4", "O.............../5", "O...O...O.o.O.../3...4...5.6.7" } },
                { "War toms", { "............o...", "....o.......o.../..............oo", "O.......O.......", "O...O...O.o.O.o./..o...o...o...o./............OOOO" } },
                { "Dry sticks", { "o.o.o.o.o.o.o.o./", "o.oOo.o.o.oOo.o./....o.......o...", "o...o...o...o...", "ooooooooOOOOrrrr" } },
            } },
            { "Salt Circle", 72, 9, 1, 0, "AAABABCD", {
                { "Kick on stone", { "O..........o..../0..........1", "O.....o....o..../0.....0....1", "O.............../0", "O...o...O.o.OO../0...1...0.3.10" } },
                { "Sand drum", { "......o.......o./o.o.o.o.o.o.o.o.", "....o..o....o..o/o.oco.oco.oco.oc", "........o......./..-...-...-...-.", "..o.o...o.o.oooo/oooooooooooooooo/............cccc" } },
                { "Monks aloft", { "O.............../0", "O.......o......./0.......1", "O.....o.....o.../4.....3.....1", "O...o...o.o.o.o./0...1...3.1.4.3" } },
                { "Finger bones", { "..........o.....", "...o......o.....", "O.............../............o...", "...o..o..o..o.oo" } },
                { "Talking drum", { "o..o..o...o.o.../....o.....-.....", "o..o..o.o.o.o.o./..-.....-...-...", "o.......o...o...", "o.oo.oo.o.oo.ooo/....O.......OOOO" } },
            } },
            { "Slow Burial", 65, 0, 0, 0, "AABACABD", {
                { "Long 808", { "O.........o...../0.........0", "O......o..o...../0......6..5", "O.............../5", "O.........o.O.O./0.........3.2.1" } },
                { "Hollow snare", { "........O......./o...o...o...o...", "........O......./o.o.o.o.o.o.o.o./..............-.", "........O.......", "........O...o.oo/o...o...o...o.o./............r.r." } },
                { "Sleeping giant", { "O.............../0", "O.........o...../0.........6", "O.............../5", "O.......O...O.../4.......3...2" } },
                { "Slow gong", { "O.............../", "O.............../........o.......", "............o...", "O.......o......./........o......./............ooo." } },
                { "Thumb piano", { "..o...o...o...../", "..o...o...o...o./....o.......o...", "o.....o.....o...", "..o.o.o...o.o.oo/o.......o......." } },
            } },
            { "Night Furnace", 130, 5, 0, 0, "AABBCBDD", {
                { "Clipped 808", { "O...O...O...O...", "O...O...O...O.o.", "O...............", "O...O...O...O.OO" } },
                { "Tight snare", { "....O.......O.../..o...o...o...o.", "....O.......O.../o.O.o.O.o.O.o.O.", "................/..o...o...o...o.", "....O.......O.oO/ooooooooooooorrr/............tttt" } },
                { "Sour bass", { "..o...o...o...o./..0...0...0...0", "..oo..oo..oo..oo/..00..00..33..44", "O......o......../0......4", "..o.o.o.o.o.oooo/..0.3.4.5.6.7654" } },
                { "Shield clap", { "....o.......o...", "....o.......o.../..........-.....", "..............o.", "....o.......o.o./............OOOO" } },
                { "Circuit congas", { "...o..o....o..o./", "..oo..o...oo..o./....o.......o...", ".......o.......o", "o.o.oo.oo.o.oooo" } },
            } },
            { "Rook Drill", 142, 1, 2, 0, "ABABCABD", {
                { "Sliding 808", { "O.....o...O..h../0.....0...4..5", "O.....o..hO..h.o/0.....0..10..5.3", "O.............h./0.............4", "O..h..O..h..O.OO/0..1..2..3..4.56" } },
                { "Trap roll", { "......O.......O./o..o..o.o..o..o.", "......O.......O./o..o..ror..o..t.", "......O........./o..o..o.o..o..o.", "......O...o...OO/o..t..o.r..t..rr/..........rr..tt" } },
                { "Sour bass", { "O.....o...o...../0.....0...4", "O.....o...o..o../0.....0...4..6", "O.............../0", "O..o..o...o.o.o./0..2..4...5.6.7" } },
                { "Tight clap", { "......O.......O.", "......O.......O./...-............", "..............O.", "......O.......Oo/............o.o." } },
                { "Bongo fire", { "..o..-....o..-../", "..o..-..o.o..-.o/....-.....-.....", ".....-.......-..", "o.oo.oo.o.oorrrr" } },
            } },
            { "Antler Fire", 108, 2, 4, 18, "AABACCBD", {
                { "Felt thump", { "O.....o...o...../", "O.....o...o.o.../0", "O.........o.....", "O..o..O..o..O.oo" } },
                { "Four hands", { "....o......o..../..o..o..o..o..o.", "....o......o..o./o.o..oo.o..o.oo.", "................/..o..o..o..o..o.", "..o.o..o..o.oooo/oooooooooooooooo/............rrrr" } },
                { "Log road", { "O.....o...o...../0.....0...4", "O..o..o...o..o../0..2..0...4..3", "O.............../0", "O..o..o..o..o.o./0..2..3..4..6.7" } },
                { "Rolling hides", { "..........o...o./......o.........", "...o......o...o./......o.......o./............oo..", "O......o......../...o.......o....", "O..o..o..o..o.o./.o..o..o..o...o./............oooo" } },
                { "Three congas", { "o..o..o.o..o..o./..o.....-.o...../.....o.......o..", "o.oo..o.o.oo..o./..o..o....o..o../.....o..o....o..", "..o.....o...../.....o.......o..", "oooo.oo.oooorrrr/....O.......O.OO" } },
            } },
            { "Torchlit Stair", 78, 4, 2, 0, "AABBAACD", {
                { "Tight kick", { "O.......o......./0.......4", "O.......o.....o./0.......4.....6", "O.............../0", "O.......O...O.o./0.......3...4.6" } },
                { "Brush and hide", { "........o......./", "....-.......o.../..-...-...-...-.", "................/-...-...-...-...", "....o.......o.oo/..o...o...o...o./..........-.-.-." } },
                { "Hall keys", { "O.o.o.o.O.o.o.o./0.2.4.7.4.2.4.2", "O.o.o.o.O.o.o.o./0.2.4.7.9.7.6.4", "O...o...O...o.../5...7...6...4", "OoooOoooOoooOooo/024746427964676." } },
                { "Gated temple", { "O.............../", "O.............../..........o.....", ".......o........", "O.......o......./....o.......o.../............o.oo" } },
                { "Music box", { "..o...o...o...o./", "..o...o...o...o./o.......o.......", "o...o...o...o...", "o.o.o.o.o.o.oooo/....O.......O..." } },
            } },
            { "Cart Chase", 168, 9, 0, 8, "AABAABCD", {
                { "Picket line", { "O.o.......oo..../", "O.o.......oo.o../0", "O.........o.....", "O.o...o.O.o..oOo" } },
                { "Broken crash", { "....O..o.o..O..o/o.o.o.o.o.o.o.o.", "....O..o.o..O..o/o.o.o.ooo.o.o.oo", "....O.......O.../o...o...o...o...", "....O..OoO..OOOO/oooooooooooo..../............rrtt" } },
                { "Broken stairs", { "O.o.......o...../0.0.......4", "O.o.......o..o.o/0.0.......4..6.7", "O.............../0", "O.o.o.o.o.o.o.o./7.6.5.4.3.2.1.0" } },
                { "Kindling", { "..............o.", "....o.......o.../.......-........", "O.............../............o...", "....o.......o.../..........o.o.o./..............OO" } },
                { "Blip row", { "...o.....o....../", "...o.....o....o./..o...o...o...o.", "o......o......o.", "oo.oo.oo.oooorrr" } },
            } },
            { "Tavern Brawl", 120, 7, 3, 45, "ABABCCAD", {
                { "Bone knock", { "O.......O......./0.......4", "O.....o.O.....o./0.....4.0.....4", "O.......o.......", "O...O...O.o.O.OO/0...4...0.4.0.44" } },
                { "Knucklebones", { "....O.......O.../o.o.o.o.o.o.o.o.", "....O.......O..o/o.oooo.oo.oooo.o", "....o.......o...", "....O...O...O.OO/oooooooooooooooo/............ccrr" } },
                { "Nailed to oak", { "O...o...O...o.../0...4...0...4", "O.o.o...O.o.o.o./0.2.4...5.4.2.1", "O.......o......./3.......4", "O.o.o.o.O.o.o.o./0.1.2.3.4.5.6.7" } },
                { "Oak logs", { "..o.......o.....", "..o...o...o...o./......-.......-.", ".......o.......o", "..o...o...o.oooo/............O.O." } },
                { "Clave and blocks", { "o..o..o...o.o.../", "o..o..o...o.o.../..o.....o.....o.", "....o.......o...", "o.oo.o.oo.o.oooo" } },
            } },
            { "Frost Vigil", 90, 11, 4, 0, "AAABAACD", {
                { "Drowned bell", { "O.............../0", "O.........o...../0.........4", "........O......./........0", "O.......O.o...../0.......3.2" } },
                { "Frost tick", { "............o.../..o.....-.o.....", "....o.......o.../..o...-...o...-.", "................/-.....-.....-...", "....o.......o.o./o.o.o.o.o.o.o.o./............c.c." } },
                { "Ice shower", { "O.....o.......o./0.....4.......7", "O..o..o...o...o./0..3..4...7...9", "........o...o.../........6...4", "O.o.o.o.o.o.o.o./9.7.6.4.3.2.0.0" } },
                { "Dying gong", { "O.............../", ".......o......../............o...", "O.............../........-.......", "O.......o......./....o.......o..." } },
                { "Rain pipes", { "...o.....-...o../", "...o..-..o...o../.......o.......o", ".....o.......-..", "o..o..o.o.o.oooo" } },
            } },
            { "Siege Engines", 100, 3, 1, 0, "ABABCABD", {
                { "Accordion", { "O......o..o...../0......0..1", "O......o..oo..o./0......0..11..3", "O.............../0", "O..o..O..o..OOOO/0..1..0..3..4310" } },
                { "Strewn iron", { "........O......./o...o...o...o...", "........O......./o.o.o.o.o.o.o.o./.......-......-.", "........o......./..o...o...o...o.", "....O...O...O.OO/o.o.o.o.o.o.oooo/............oorr" } },
                { "Ripping chain", { "O......o..o...../0......0..1", "O..o...o..o..o../0..0...0..1..3", "O.............../1", "O.O.O.O.O.O.OOOO/0.0.1.1.3.3.4567" } },
                { "Whole legion", { "........o.......", "........o......./...........o.o..", "O.............../............o...", "O.....O.....O.O./..o.....o......./....o.....o...o./............OOOO" } },
                { "Marimba row", { "o.....o...o...../...o....o.......", "o..o..o...o..o../...o....o......./......o.......o.", "..o.......o.....", "o.o.o.o.o.o.oooo/.o...o...o...o.." } },
            } },
            { "Pilgrim Dust", 102, 2, 3, 25, "AABAABCD", {
                { "Felt thump", { "O.....o.O......./0.....4.0", "O.....o.O..o..../0.....4.0..6", "O.......O.......", "O.....o.O..o.o.o/0.....4.0..3.4.6" } },
                { "Sand shaker", { "....o.......o.../oooooooooooo....", "....o..-....o.../o-o-o-o-o-o-o-o-", "................/o.o.o.o.o.o.o.o.", "....o..o.o..o.oo/o-o-o-o-o-o-oooo/..............rr" } },
                { "Reed boats", { "O..o..o...o...../0..2..4...3", "O..o..o...o.o.../0..2..4...5.4", "O.......o......./3.......4", "O..o..o.o..o.oo./0..2..4.5..6.76" } },
                { "Marching palms", { "....o.......o...", "....o.......o.../..o.......o.....", "..........o...o.", "....o.......o.oo/..o...o...o...o." } },
                { "Clay jars", { "..o..o....o..o../.......o.......o", "..o..o..o.o..o../....o.......o.../.......o.......o", "o.....o.....o...", "o.oo.o.oo.oorrrr" } },
            } },
            { "Iron Wedding", 124, 6, 2, 0, "ABABCCBD", {
                { "Hard lesson", { "O...O...O...O.../", "O...O...O...O..o", "O.......O...O...", "O...O...O.O.OOOO" } },
                { "Glass snare", { "....O.......O.../..o...o...o...o.", "....O.......O.../o.o.o.o.o.o.o.o./..............-.", "........o......./..o...o...o...o.", "....O...O...O.OO/oooooooooooooooo/........rr..tttt" } },
                { "Two ropes", { "..o...o...o...o./..0...0...4...4", "O.o..o.oO.o..o.o/0.4..3.45.4..6.7", "O.......O......./0.......5", "O.o.O.o.O.o.OOOO/0.2.3.4.5.6.7987" } },
                { "Gold splash", { "..............o.", "....o.......o.../..............o.", "O.............../........o.......", "....o.......o.../O.......O......./............OOOO" } },
                { "Cowbell street", { "o..o..o.....o.o./", "o..o..o.o...o.o./..o.......o.....", "....o.......o...", "o.o.oo.oo.o.oooo/....O.......O.O." } },
            } },
            // ---------- medieval (from kMedieval): dances in 12/8, chant and watch in straight time ----------
            { "Saltarello", 126, 2, 3, 0, "AABBAACD", {
                { "Felt thump", { "O.....o...../0.....4.....", "O..-..O..-../0..4..0..4..", "O.........../0", "O.....o..o.o/0.....4..4.4" } },
                { "Sand shaker", { "o-oo-oo-oo-o", "O-oO-oO-oO-o", "o..o..o..o..", "o-oo-oOoooro" } },
                { "Hall keys", { "O.oO.oOooO../0.12.12344..", "O.oO.oO.oOoo/4.54.32.1210", "O.....O...../7.....4.....", "OooOooOooO../0122344567.." } },
                { "Marching palms", { "......o.....", "...o.....o../......o.....", "O.....o.....", "......o..ooo" } },
                { "Tabla pair", { "B.-s.-B-.s.-/...o.....o..", "B-os-oB-os-o/...o.....o..", "O.....o.....", "B-ss-sBsssss" } },
            } },
            { "Royal Estampie", 96, 7, 3, 0, "AABBCCDD", {
                { "War drum", { "O.....O...../0.....4.....", "O..o..O..o../0..0..4..4..", "O.........../0", "O.....O..ooo/0.....4..444" } },
                { "Brush and hide", { "o.ooo.o.ooo.", "O.o.ooO.o.oo", "...o.....o..", "O.ooooOooooo" } },
                { "Nailed to oak", { "O.oO.oO.oO../0.21.02.34..", "O.oO.oOooO../4.54.65434..", "O..O..O..O../7..6..4..3..", "O.oO.oO..O../2.10.10..0.." } },
                { "Gated temple", { "O...........", "O.....o.....", "......O.....", "O.....o..o.." } },
                { "Small bells", { "O.....o...../...o.....o..", "o..o..o..o../.....o.....o", "o.o.o.o.o.o.", "o..o..o.oooo" } },
            } },
            { "Cloister Chant", 58, 4, 1, 0, "AABAABCD", {
                { "Drowned bell", { "O.............../0", "O.......o......./0.......4", "........O......./0", "O.......o...o.../0.......1...0" } },
                { "Frost tick", { "............o...", "....o.......o...", "........-.......", "....o.......o.o." } },
                { "Monks aloft", { "O...O...O.o.O.../0...1...2.1.0...", "O...O...O.o.O.../4...3...4.5.4...", "O.......O......./4.......2.......", "O...O...O.o.O.../3...2...1.1.0..." } },
                { "Slow gong", { "O...............", "O.......o.......", "........O.......", "O...........o..." } },
                { "Temple blocks", { "..o.......o.....", "o...o...o...o...", "O...............", "o...o...o.o.o.oo" } },
            } },
            { "Tourney Day", 108, 5, 3, 0, "ABABCCAD", {
                { "War drum", { "O...o...O...o.../0...4...0...4...", "O..oO...O..oO.../0..04...0..04...", "O.......O......./4.......4.......", "O...O...O.o.OOOO/0...0...4.4.4444" } },
                { "War snare", { "O..ooo..O..ooo..", "O.ooO.ooO.ooO.rr", "....o.......o...", "o.o.o.o.OOOOrrrr" } },
                { "Far horns", { "O..oO...O...O.../0..04...4...4...", "O..oO...O.o.O.../4..47...6.5.4...", "O.......O......./3.......4.......", "O...O...O.o.O.../0...2...4.5.7..." } },
                { "War toms", { "....o.......o...", "....o.......o.o./..o...o...o...o.", "O.......O.......", "o.o.o.o.OOOOOOOO" } },
                { "Talking drum", { "O..o..O.o..o..o.", "O..o..O.O.oo..o./....o.......o...", "o.......o...o...", "o.oo.oo.o.oo.ooo" } },
            } },
            { "Feast Branle", 116, 9, 0, 0, "AABBAACD", {
                { "Bone knock", { "O.....o...../0.....4.....", "O..o..O..o../0..4..0..4..", "......O...../......4.....", "O.....o.oo.o/0.....4.44.4" } },
                { "Knucklebones", { "...o.....o..", "o.oo.oo.oo.o", "o..o..o..o..", "o.oo.oo.oooo" } },
                { "Reed boats", { "O.oO..O.oO../0.12..4.32..", "O.oO.oO.oO../4.56.75.43..", "O.....o...../3.....2.....", "OooO.oO..O../0122.34..0.." } },
                { "Oak logs", { "...o.....o..", "O..o..O..o../......o.....", "O.....O.....", "o..o..o.oooo" } },
                { "Clay jars", { "O.o..oO.o..o", "O.oo.oO.oo.o/...o.....o..", "o.....o.....", "o.oo.oo.oooo" } },
            } },
            { "Plague Bell", 54, 11, 1, 0, "AAABAACD", {
                { "Siege bell", { "O.............../0", "O.......O......./0.......1.......", "........O......./........4.......", "O.......O...o.../0.......1...0..." } },
                { "Tithe box", { "........o.......", "....-...o...-...", "..............-.", "....o...o...o.o." } },
                { "Drowned choir", { "O.......O......./0.......1.......", "O...O...O...O.../4...3...1...0...", "O.............../5", "O.......O...O.../3.......2...1..." } },
                { "Dying gong", { "O...............", "O...........o...", "......o.........", "O.......O......." } },
                { "Log song", { "O..........o....", "O.....o.....o...", "....o...........", "o.......o.o.o..." } },
            } },
            { "Watch on the Wall", 84, 4, 3, 0, "AABAABCD", {
                { "Kick on stone", { "O.......o......./0.......4.......", "O.....o.O......./0.....4.0.......", "O.............../0", "O...o...O.o.o.o./0...4...0.3.4.6." } },
                { "Night watch", { "....o.......o...", "..o.o.....o.o...", "o.......o.......", "....o...o.o.oooo" } },
                { "Gut line", { "O.o.o.o.O.o.o.o./0.4.7.4.0.4.7.4.", "O.o.o.o.O.o.o.o./3.7.9.7.2.6.9.6.", "O...O...O...O.../0...2...3...4...", "O.o.o.o.O.o.o.../4.3.2.1.0.1.0..." } },
                { "Tortoise step", { "O.......o.......", "O...o...O...o...", "....o...........", "o.o.o.o.O.O.oooo" } },
                { "Night council", { "O.......o..o....", "O..o..o.o..o..o./....o.......o...", "......o.......o.", "o..o..o.o.o.oooo" } },
            } },
            { "Green Man Jig", 132, 0, 3, 0, "AABBCCBD", {
                { "Tight kick", { "O..o..O..o../0..0..4..4..", "O.oo.oO.oo.o/0.00.04.44.4", "O.....O...../0.....3.....", "O..o..OooOoo/0..0..444444" } },
                { "Four hands", { "..o..o..o..o", ".oo.oo.oo.oo", "...o.....o..", ".oo.oo.oorrr" } },
                { "Whistler", { "O.oO.oO.oOoo/0.24.23.1210", "O.oO.oO.oOoo/7.64.64.2432", "O..O..O..O../4..4..3..1..", "OooOooOooO../0121232347.." } },
                { "Rolling hides", { "...o.....o..", "...o..o..o.o", "O.....O.....", "...o..o.oooo" } },
                { "Bongo fire", { "o..s.oo..s.o", "o.os.oo.os.o/......o.....", "O.....s.....", "o.os.oossoss" } },
            } },
        };
        return s[std::clamp (i, 0, kSongs - 1)];
    }

    // one bar into a page. strokes: the rows' letters choose a stroke (0 open, 1 slap, 2 mute, 3 bass as given)
    struct Strokes { int open = 0, slap = 0, mute = 0, bass = 0; };
    inline void write (steps::Page& p, const char* bar, int lanes, bool tuned, int swing, const Strokes* strokes = nullptr)
    {
        p.wipe(); int len = 0; while (bar[len] != 0 && bar[len] != '/') ++len;
        const bool lilt = len == 12 || len == 24;                        // 1/8T: twelve of them are one bar, so the order line still fits
        p.length.store (lilt ? len : std::clamp (len > 16 ? 32 : 16, 1, steps::kMax)); p.rate.store (lilt ? 2 : 3); p.swing.store (lilt ? 0 : swing);
        const char* row = bar;
        for (int lane = 0; *row != 0 && lane < (tuned ? 1 : lanes); ++lane)
        {
            int i = 0;
            for (; row[i] != 0 && row[i] != '/'; ++i)
            {
                const char ch = row[i]; if (ch == '.' || i >= steps::kMax) continue;
                const int k = steps::Pattern::cell (lane, i);
                p.on[k].store (1); p.velocity[k].store ((std::uint8_t) (ch == 'O' || ch == 'S' || ch == 'B' ? 120 : ch == 'C' ? 112 : ch == '-' ? 58 : 92));
                p.chance[k].store ((std::uint8_t) (ch == 'c' ? 50 : ch == 'C' ? 75 : 100)); p.repeats[k].store ((std::uint8_t) (ch == 'r' ? 2 : ch == 't' ? 3 : 1));
                p.slide[k].store (ch == 'h' ? 1 : 0); p.mark[k].store (ch == 'm' ? 1 : 0);
                if (strokes != nullptr) p.row[k].store ((std::uint8_t) (ch == 's' || ch == 'S' ? strokes->slap : ch == 'u' || ch == 'U' ? strokes->mute : ch == 'b' || ch == 'B' ? strokes->bass : strokes->open));
            }
            row += i; if (*row == '/') ++row;
        }
        if (tuned && *row != 0) for (int i = 0; row[i] != 0 && i < steps::kMax; ++i)
        {
            const char d = row[i]; p.row[i].store ((std::uint8_t) (d >= '0' && d <= '9' ? d - '0' : d >= 'a' && d <= 'e' ? d - 'a' + 10 : 0));
        }
    }
    // all four patterns, each in its place (the one that plays is the pattern itself)
    inline void writeAll (steps::Pattern& pat, const Part& part, bool tuned, int swing, const Strokes* strokes = nullptr)
    {
        for (int s = 0; s < steps::kSlots; ++s) write (s == pat.slot.load() ? static_cast<steps::Page&> (pat) : pat.kept[s], part.bar[s], pat.lanes(), tuned, swing, strokes);
    }
    inline roll::Band bandOf (const Song& s) { roll::Band b; b.key = s.key; b.mode = s.mode; b.swing = s.swing; return b; }
}}
