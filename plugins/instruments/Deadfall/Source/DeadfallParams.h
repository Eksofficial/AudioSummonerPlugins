#pragma once

// Deadfall's controls, presets and help. The ten dials of the window come first, then its four buttons, then the drawer.

#include "SkParams.h"
#include "SkScatter.h"
#include "SkSteps.h"
#include "DeadfallMachine.h"

namespace dfl
{
    enum Param
    {
        pHammer = 0, pDrop, pSpring, pDecay, pFloor, pGrowl, pHold, pEcho, pDrive, pYard,      // the dials
        pHang, pOver, pLetGo, pGrowlKind,                                                       // the buttons and the ring magnet
        pFallSync, pFallTime, pHeft, pSettle, pClick, pFrame, pRubble, pCoils, pYardTime, pWidth,   // the drawer
        pVoices, pGlide, pVelocity, pTakes, pVary, pCatch, pTune, pVolume,
        pFold, pClip, pLowCut,                                                                  // (0.3.0; at the end, so that older projects keep theirs)
        pRandom, pRandomEnd = pRandom + 10,                                                    // a random amount for each dial, in the order of kDials
        kNumParams = pRandomEnd
    };
    constexpr int kNumDials = 10;
    inline constexpr int kDials[kNumDials] = { pHammer, pDrop, pSpring, pDecay, pFloor, pGrowl, pHold, pEcho, pDrive, pYard };

    inline const char* const kHangNames[] = { "Iron", "Bell", "Bone", "Glass", "Two irons", "Three irons" };
    inline const char* const kOverNames[] = { "Stone", "Water", "Plate", "Drum" };
    inline const char* const kLetGoNames[] = { "Off", "Hum", "Hoist", "Clunk", "Tumble" };
    inline const char* const kGrowlNames[] = { "Pushed", "Between", "Switched", "Torn" };
    inline const char* const kFallNames[] = { "Free", "1/8", "1/4", "1/2", "1 bar" };
    inline const char* const kVoiceNames[] = { "One", "Four" };
    inline const char* const kTakeNames[] = { "New each hit", "The same", "Eight in turn" };

    inline const sk::ParamInfo kParams[kNumParams] = {
        sk::cont ("hammer", "Hammer", 0, 100, 1, 55, 0, "%"),
        sk::cont ("drop", "Drop", 0, 36, 1, 20, 0, "st"),
        sk::cont ("spring", "Spring", 0, 100, 1, 25, 0, "%"),
        sk::cont ("decay", "Decay", 0.12f, 4, 0.01f, 0.45f, 2, "s", 0.7f),
        sk::cont ("floor", "Floor", 0, 100, 1, 0, 0, "%"),
        sk::cont ("growl", "Growl", 0, 100, 1, 0, 0, "%"),
        sk::cont ("hold", "Hold", 0, 100, 1, 0, 0, "%"),
        sk::cont ("echo", "Echo", 0, 100, 1, 0, 0, "%"),
        sk::cont ("drive", "Drive", 0, 100, 1, 7, 0, "%"),
        sk::cont ("yard", "Yard", 0, 100, 1, 0, 0, "%"),
        sk::choice ("hang", "Hang", kHangNames, 0),
        sk::choice ("over", "Over", kOverNames, 0),
        sk::choice ("letgo", "Fall", kLetGoNames, 0),
        sk::choice ("growlkind", "Growl kind", kGrowlNames, 0),
        sk::choice ("fallsync", "Lands after", kFallNames, 2),
        sk::cont ("falltime", "Free time", 120, 3000, 1, 577, 0, "ms", 700),
        sk::cont ("heft", "Hammer weight", 10, 150, 1, 30, 0, "%", 45),
        sk::cont ("settle", "Settle", 5, 200, 1, 22, 0, "ms", 40),
        sk::cont ("click", "Hammer ring", 0, 100, 1, 50, 0, "%"),
        sk::cont ("frame", "Timber", 0, 100, 1, 30, 0, "%"),
        sk::cont ("rubble", "Rubble", 0, 100, 1, 60, 0, "%"),
        sk::cont ("coils", "Coils", 0, 100, 1, 30, 0, "%"),
        sk::cont ("yardtime", "Yard length", 0.4f, 6, 0.1f, 1.5f, 1, "s", 1.8f),
        sk::cont ("width", "Width", 0, 100, 1, 50, 0, "%"),
        sk::choice ("voices", "Voices", kVoiceNames, 0),
        sk::cont ("glide", "Glide", 0, 500, 1, 0, 0, "ms", 120),
        sk::cont ("velocity", "Velocity", 0, 100, 1, 80, 0, "%"),
        sk::choice ("takes", "Takes", kTakeNames, 0),
        sk::cont ("vary", "Vary", 0, 100, 1, 0, 0, "%"),
        sk::toggle ("catch", "Catch it first", true),
        sk::cont ("tune", "Tune", -24, 24, 0.01f, 0, 2, "st"),
        sk::cont ("volume", "Volume", -24, 6, 0.1f, 0, 1, "dB"),
        sk::cont ("fold", "Fold", 0, 100, 1, 0, 0, "%"),
        sk::cont ("clip", "Clip", 0, 100, 1, 0, 0, "%"),
        sk::cont ("lowcut", "Low cut", 15, 150, 1, 15, 0, "Hz", 45),
        sk::scatter::amount ("hammerrnd", "Hammer random"),
        sk::scatter::amount ("droprnd", "Drop random"),
        sk::scatter::amount ("springrnd", "Spring random"),
        sk::scatter::amount ("decayrnd", "Decay random"),
        sk::scatter::amount ("floorrnd", "Floor random"),
        sk::scatter::amount ("growlrnd", "Growl random"),
        sk::scatter::amount ("holdrnd", "Hold random"),
        sk::scatter::amount ("echornd", "Echo random"),
        sk::scatter::amount ("drivernd", "Drive random"),
        sk::scatter::amount ("yardrnd", "Yard random"),
    };

    inline const char* help (int i)
    {
        switch (i)
        {
            case pHammer:    return "The face of the hammer: soft felt at 0, hard iron at 100.";
            case pDrop:      return "How far above the note the hit starts, in semitones, before it falls to the note. Harder hits start higher still.";
            case pSpring:    return "How much the spring tightens as it stretches: a harder hit then raises the start of the note.";
            case pDecay:     return "How long the weight swings. The two side magnets brake it: close is a short knock, far is a long ring.";
            case pFloor:     return "How high the floor under the weight is: Off is out of reach, 100 is struck on every swing.";
            case pGrowl:     return "A magnet round the weight shoves it as it swings. Tap the ring magnet for another kind.";
            case pHold:      return "The magnets keep the swing alive while a key is down, so the note plays as long as you hold it.";
            case pEcho:      return "The hit runs along the spring and comes back as a falling chirp.";
            case pDrive:     return "Saturation: it fills in the harmonics that carry a low note on small speakers.";
            case pYard:      return "An open-air tail round the machine.";
            case pHang:      return "What hangs on the spring. The bell rings in tune with the note, bone knocks, glass sings; two or three irons pull against each other.";
            case pOver:      return "What the weight lands on. Stone cracks, water splashes, the plate clangs, the drum skin booms in tune.";
            case pLetGo:     return "Off: the hammer strikes. Otherwise the top magnet lifts the weight and lets it fall. Hum charges up, Hoist hits and climbs, Clunk is near silence, Tumble falls again and again.";
            case pGrowlKind: return "Pushed from below, Between two magnets, Switched on and off, or Torn in two between them.";
            case pFallSync:  return "How long after the note the weight lands: a beat length of the host, or Free. Put the note that much early to land on the beat.";
            case pFallTime:  return "The time from the note to the landing when Lands after is Free.";
            case pHeft:      return "A heavier hammer stays on the weight longer: rounder, less click.";
            case pSettle:    return "How fast the pitch falls to the note after a hit.";
            case pClick:     return "How much of the hammer's own ring you hear.";
            case pFrame:     return "The creak of the timber frame.";
            case pRubble:    return "Chips of stone, or splinters of glass, thrown by a hard landing.";
            case pCoils:     return "The ring of the spring's coils when the magnet lets go.";
            case pYardTime:  return "How long the yard takes to fall silent.";
            case pWidth:     return "How wide the rubble, the splash, the bell and the yard spread. The low note always stays in the middle.";
            case pVoices:    return "One machine, as a kick or a bassline; or four, so hits overlap and chords ring.";
            case pGlide:     return "With one voice: a key pressed while another is down slides the note there instead of striking again. 0 is off.";
            case pVelocity:  return "How much a key's velocity changes the hit.";
            case pTakes:     return "New each hit: every hit differs. The same: it never does. Eight in turn: eight takes, round and round.";
            case pVary:      return "How much the takes differ, in strength, face and spot. The rubble always follows the take.";
            case pCatch:     return "The weight is caught before each hit, so every kick starts alike. Off: a hit lands on a machine that is still moving.";
            case pTune:      return "Tunes the machine, in semitones.";
            case pVolume:    return "Level, before the limiter that keeps the output under 0 dB.";
            case pFold:      return "Folds the swing back on itself: a hit starts bright and buzzing and clears as it dies away.";
            case pClip:      return "Cuts the tops off flat: harder and louder than Drive, which rounds them.";
            case pLowCut:    return "Takes out what lies under it. At 30 Hz a kick loses only what speakers cannot play, and gets louder in the mix. All the way down is off.";
            default:         return i >= pRandom && i < pRandomEnd ? "How far each hit may move this dial by itself, either way, for that hit only. You can also right-drag the dial." : "";
        }
    }

    // ---------- presets ----------
    struct Extra { int note; float hold; };   // the key the window plays for it, and how long it holds it (seconds)

    // (values in the window's units; the same sounds as the browser preview for the first sixteen)
    inline const std::vector<sk::Preset>& presets()
    {
        const float off = 0.0f;
        auto at = [] (double x) { return (float) std::round (100.0 * (1.0 - x / 1.74)); };              // the preview's floor position
        auto dr = [] (double d) { return (float) std::round (100.0 * (d - 1.0) / 3.0); };               // and its drive
        static const std::vector<sk::Preset> v = [&]
        {
            std::vector<sk::Preset> all = {
            { "Tight kick",     {} },   // (what the controls start at)
            { "Long 808",       { { pDecay, 1.8f }, { pDrop, 14 }, { pSpring, 15 }, { pHammer, 35 }, { pDrive, dr (1.6) } } },
            { "Kick on stone",  { { pDecay, .8f }, { pSettle, 40 }, { pFloor, at (.45) }, { pHammer, 60 }, { pRubble, 70 }, { pYard, 25 } } },
            { "Three weights",  { { pDecay, 2.6f }, { pDrop, 9 }, { pSettle, 70 }, { pHang, 5 }, { pHammer, 70 }, { pHeft, 60 }, { pYard, 60 }, { pYardTime, 2.4f }, { pDrive, dr (1.8) }, { pFrame, 50 }, { pVary, 30 } } },
            { "Magnet growl",   { { pDecay, .9f }, { pDrop, 10 }, { pSpring, 50 }, { pHammer, 60 }, { pGrowl, 70 }, { pFrame, 50 } } },
            { "Let it fall",    { { pDecay, 2.4f }, { pDrop, 16 }, { pSettle, 50 }, { pHammer, 80 }, { pHeft, 50 }, { pLetGo, 1 }, { pRubble, 100 }, { pYard, 60 }, { pYardTime, 2.4f }, { pDrive, dr (1.8) }, { pVary, 30 } } },
            { "War drum",       { { pDecay, .7f }, { pDrop, 7 }, { pSettle, 40 }, { pSpring, 40 }, { pHammer, 35 }, { pOver, 3 }, { pFloor, at (.3) }, { pRubble, off }, { pYard, 45 }, { pYardTime, 1.8f }, { pDrive, dr (1.5) }, { pVolume, -1.3f }, { pVary, 30 } } },
            { "Siege bell",     { { pDecay, 1.6f }, { pDrop, 6 }, { pHammer, 85 }, { pHang, 1 }, { pHeft, 50 }, { pYard, 50 }, { pYardTime, 2.6f }, { pEcho, 20 }, { pVolume, -.9f }, { pVary, 30 } } },
            { "Drowned bell",   { { pDecay, 1.8f }, { pDrop, 10 }, { pHammer, 70 }, { pHang, 1 }, { pOver, 1 }, { pLetGo, 1 }, { pYard, 70 }, { pYardTime, 2.6f }, { pEcho, 35 }, { pVary, 30 } } },
            { "Bone knock",     { { pDecay, .28f }, { pDrop, 16 }, { pSettle, 16 }, { pHammer, 75 }, { pHang, 2 }, { pSpring, 50 }, { pFrame, 50 }, { pEcho, 12 }, { pVary, 25 } } },
            { "Iron gate",      { { pDecay, 1.4f }, { pDrop, 9 }, { pHammer, 90 }, { pOver, 2 }, { pFloor, at (.22) }, { pRubble, 20 }, { pHeft, 60 }, { pYard, 40 }, { pYardTime, 2 }, { pDrive, dr (1.6) }, { pVolume, -2.9f }, { pVary, 30 } } },
            { "Glass heart",    { { pDecay, 1.1f }, { pHammer, 90 }, { pHang, 3 }, { pLetGo, 3 }, { pRubble, 100 }, { pYard, 50 }, { pEcho, 25 }, { pVary, 30 } } },
            { "Torn in two",    { { pDecay, 2.2f }, { pDrop, 5 }, { pSpring, 40 }, { pHammer, 60 }, { pGrowl, 85 }, { pGrowlKind, 3 }, { pHold, 55 }, { pDrive, dr (2.2) }, { pFrame, 50 }, { pVolume, -1.4f } } },
            { "Held breath",    { { pDecay, 1.2f }, { pDrop, 7 }, { pSpring, 50 }, { pHammer, 30 }, { pGrowl, 55 }, { pGrowlKind, 1 }, { pHold, 80 }, { pDrive, dr (1.7) }, { pYard, 25 } } },
            { "Tumbledown",     { { pHammer, 80 }, { pLetGo, 4 }, { pRubble, 80 }, { pYard, 35 }, { pDrive, dr (1.5) }, { pVary, 30 } } },
            { "Spring ghost",   { { pDecay, .35f }, { pDrop, 24 }, { pSettle, 20 }, { pHammer, 80 }, { pEcho, 90 }, { pYard, 30 }, { pVolume, -4.2f } } },
            // made for the plugin
            { "Sliding 808",    { { pDecay, 2.6f }, { pDrop, 12 }, { pSpring, 20 }, { pHammer, 30 }, { pDrive, 32 }, { pGlide, 90 } } },
            { "Felt thump",     { { pDecay, .38f }, { pDrop, 9 }, { pSettle, 45 }, { pSpring, 10 }, { pHammer, 8 }, { pHeft, 90 }, { pClick, 15 }, { pFrame, 60 }, { pDrive, 14 } } },
            { "Picket line",    { { pDecay, .3f }, { pDrop, 26 }, { pSettle, 12 }, { pHammer, 95 }, { pClick, 85 }, { pFrame, 70 }, { pFloor, 62 }, { pRubble, 45 }, { pDrive, 24 }, { pVolume, -1.5f }, { pVary, 20 } } },
            { "Switchyard",     { { pDecay, 2.4f }, { pDrop, 6 }, { pHammer, 45 }, { pGrowl, 75 }, { pGrowlKind, 2 }, { pHold, 65 }, { pDrive, 34 }, { pEcho, 15 }, { pVolume, -1.5f } } },
            { "Hoist the bell", { { pDecay, 2.6f }, { pDrop, 10 }, { pHammer, 80 }, { pHang, 1 }, { pOver, 2 }, { pLetGo, 2 }, { pFallSync, 3 }, { pYard, 60 }, { pYardTime, 3 }, { pDrive, 18 }, { pVolume, -2.5f }, { pVary, 30 } } },
            { "Black ice",      { { pDecay, 1.3f }, { pDrop, 14 }, { pHammer, 88 }, { pHang, 3 }, { pOver, 1 }, { pFloor, 72 }, { pRubble, 90 }, { pEcho, 45 }, { pYard, 55 }, { pYardTime, 3 }, { pVary, 40 } } },
            { "Marrow roll",    { { pDecay, .5f }, { pDrop, 8 }, { pHammer, 70 }, { pHang, 2 }, { pOver, 3 }, { pLetGo, 4 }, { pRubble, 20 }, { pYard, 40 }, { pDrive, 15 }, { pVolume, -2 }, { pVary, 40 } } },
            { "The gate falls", { { pDecay, 3.4f }, { pDrop, 18 }, { pSettle, 80 }, { pHang, 5 }, { pOver, 2 }, { pLetGo, 1 }, { pFallSync, 4 }, { pRubble, 100 }, { pYard, 75 }, { pYardTime, 3.6f }, { pDrive, 36 }, { pWidth, 80 }, { pVolume, -2 }, { pVary, 40 } } },
            // folded, clipped and cut (0.3.0)
            { "Folded iron",    { { pDecay, .9f }, { pDrop, 16 }, { pHammer, 60 }, { pFold, 42 }, { pDrive, 18 }, { pLowCut, 30 }, { pVolume, -2.0f } } },
            { "Warehouse door", { { pDecay, .55f }, { pDrop, 22 }, { pSettle, 24 }, { pHammer, 55 }, { pHeft, 35 }, { pClip, 72 }, { pDrive, 45 }, { pYard, 18 }, { pYardTime, .9f }, { pLowCut, 32 }, { pVolume, -2.8f } } },
            { "Clipped 808",    { { pDecay, 2.2f }, { pDrop, 13 }, { pSpring, 15 }, { pHammer, 28 }, { pClip, 48 }, { pDrive, 30 }, { pGlide, 70 }, { pLowCut, 30 }, { pVolume, -3.0f } } },
            { "Accordion",      { { pDecay, 2.4f }, { pDrop, 7 }, { pSpring, 35 }, { pHammer, 35 }, { pHold, 60 }, { pFold, 68 }, { pDrive, 12 }, { pLowCut, 28 }, { pVolume, -3.3f } } },
            { "Rust eater",     { { pDecay, 2.0f }, { pDrop, 6 }, { pHammer, 50 }, { pGrowl, 70 }, { pGrowlKind, 2 }, { pHold, 50 }, { pFold, 55 }, { pClip, 40 }, { pDrive, 25 }, { pLowCut, 34 }, { pVolume, -4.1f } } },
            { "Short fuse",     { { pDecay, .24f }, { pDrop, 30 }, { pSettle, 14 }, { pHammer, 80 }, { pClip, 60 }, { pFold, 25 }, { pDrive, 30 }, { pLowCut, 40 }, { pVolume, 1.9f } } },
            { "Hard lesson",    { { pDecay, .42f }, { pDrop, 20 }, { pSettle, 20 }, { pSpring, 45 }, { pHammer, 70 }, { pClick, 70 }, { pClip, 90 }, { pDrive, 60 }, { pLowCut, 45 }, { pVolume, -1.8f } } },
            { "Crushed bell",   { { pDecay, 1.8f }, { pDrop, 8 }, { pHammer, 80 }, { pHang, 1 }, { pFold, 38 }, { pClip, 35 }, { pYard, 45 }, { pYardTime, 2.4f }, { pEcho, 18 }, { pLowCut, 30 }, { pVary, 25 }, { pVolume, -3.6f } } },
            { "Fault line",     { { pDecay, 3 }, { pDrop, 16 }, { pSettle, 70 }, { pHang, 5 }, { pLetGo, 1 }, { pFallSync, 3 }, { pHammer, 75 }, { pRubble, 90 }, { pFold, 50 }, { pDrive, 30 }, { pYard, 60 }, { pYardTime, 3 }, { pLowCut, 26 }, { pVary, 35 }, { pVolume, -2.6f } } },
            { "Buzz saw oak",   { { pDecay, .7f }, { pDrop, 12 }, { pHammer, 65 }, { pGrowl, 60 }, { pGrowlKind, 1 }, { pFrame, 80 }, { pFold, 80 }, { pClip, 25 }, { pLowCut, 36 }, { pVary, 20 }, { pVolume, -3.2f } } },
            };
            // the other presets were made from these four
            for (size_t i = 1; i < all.size(); ++i)
                for (const auto& b : { std::pair<int, float> { pDecay, 0.5f }, { pDrop, 12.0f }, { pSettle, 30.0f }, { pSpring, 30.0f } })
                    if (std::none_of (all[i].values.begin(), all[i].values.end(), [&b] (const auto& q) { return q.first == b.first; })) all[i].values.push_back (b);
            return all;
        }();
        return v;
    }
    constexpr int kNumPresets = 34;
    inline Extra presetExtra (int i)
    {
        static const Extra e[kNumPresets] = { { 31, 0 }, { 29, 0 }, { 30, 0 }, { 24, 0 }, { 31, 0 }, { 26, 0 }, { 29, 0 }, { 31, 0 }, { 28, 0 }, { 34, 0 }, { 26, 0 }, { 33, 0 }, { 26, 1.4f }, { 24, 1.4f }, { 28, 0 }, { 36, 0 },
                                              { 28, 0 }, { 29, 0 }, { 33, 0 }, { 26, 1.4f }, { 28, 0 }, { 34, 0 }, { 29, 0 }, { 24, 0 },
                                              { 31, 0 }, { 31, 0 }, { 29, 0 }, { 26, 1.4f }, { 26, 1.4f }, { 33, 0 }, { 31, 0 }, { 31, 0 }, { 24, 0 }, { 29, 0 } };
        return i >= 0 && i < kNumPresets ? e[i] : Extra { 31, 0.0f };
    }

    // ---------- each preset's own pattern ----------
    // hits: . rest, O hard, o plain, - soft, c by chance, C hard and mostly, r twice, t three times, h slides into the note.
    // notes: the step of the scale above the preset's key (empty: all on the key).
    struct Groove { const char* hits; const char* notes; int scale, swing; };
    inline const Groove& presetGroove (int i)
    {
        static const Groove g[kNumPresets] = {
            { "O...o...O...o...", "", 0, 0 },
            { "O......o..O.....O.....r.h.......", "0......0..0.....0.....5.3.......", 0, 0 },
            { "O..-..O...o.-...", "", 0, 0 },
            { "O...........O.......o...........", "0...........0.......3...........", 0, 0 },
            { "O..o..h.o..c....", "0..0..3.0..5....", 2, 0 },
            { "O...............O.......C.......", "", 0, 0 },
            { "O..OO..oO..Or.o.", "", 0, 0 },
            { "O.......o.......O...c...o.......", "0.......4.......0...7...3.......", 0, 0 },
            { "O...........c...O...............", "0...........1...0...............", 2, 0 },
            { "O..o.co..o-.o.c.", "", 0, 30 },
            { "O.....o.O...C...", "", 2, 0 },
            { "O.........c.....", "", 2, 0 },
            { "O.......h.......O.....h.h.......", "0.......1.......0.....3.1.......", 2, 0 },
            { "O...............o.......h.......", "0...............5.......4.......", 0, 0 },
            { "O.....C.........", "", 0, 0 },
            { "O..o...c..o..r..", "0..7...4..0..3..", 0, 0 },
            { "O..h...o.h..o.h.O..h...o..h.o.h.", "0..5...0.3..0.2.0..7...0..5.3.1.", 0, 0 },
            { "O.....-.O..-....", "", 0, 20 },
            { "O.o.O.o.O.o.O-o-", "", 0, 0 },
            { "O...o...O..co...", "0...0...0..20...", 2, 0 },
            { "O...............o...............", "0...............4...............", 0, 0 },
            { "O......c....o...O....c..........", "0......1....0...0....5..........", 2, 0 },
            { "O.......C.......", "", 0, 0 },
            { "O...............................", "", 2, 0 },
            { "O..o..o.O..o.ro.", "0..0..2.0..0.20.", 0, 0 },
            { "O.....o.O.....rr", "", 0, 0 },
            { "O......h..O..r..O...h..o..o..h..", "0......3..0..0..0...5..3..2..1..", 0, 0 },
            { "O..o..O..o..O.o.", "0..2..4..2..5.4.", 0, 0 },
            { "O.ooO.c.O.ooO.t.", "0.001.0.0.001.0.", 2, 0 },
            { "O.rO..r.O.rOt...", "", 0, 0 },
            { "O.....O...o.....O.....O.....o.rt", "", 0, 0 },
            { "O.......o...c...", "0.......6...4...", 4, 0 },
            { "O..-....c.......O.......-....C..", "0..0....1.......0.......0....3..", 2, 0 },
            { "O-o-O-o-O-orO-tt", "0000300050007575", 2, 0 },
        };
        return g[std::clamp (i, 0, kNumPresets - 1)];
    }
    inline void showOff (sk::steps::Pattern& p, int preset)
    {
        preset = std::clamp (preset, 0, kNumPresets - 1); const auto& g = presetGroove (preset); const int n = (int) std::char_traits<char>::length (g.hits), notes = (int) std::char_traits<char>::length (g.notes);
        p.clear(); p.length.store (n); p.rate.store (3); p.swing.store (g.swing); p.note.store (presetExtra (preset).note); p.scale.store (g.scale); p.keyChosen.store (false);
        for (int i = 0; i < n && i < sk::steps::kMax; ++i)
        {
            const char c = g.hits[i]; if (c == '.') continue;
            p.on[i].store (1); p.velocity[i].store ((std::uint8_t) (c == 'O' ? 122 : c == 'C' ? 112 : c == '-' ? 58 : 92));
            p.chance[i].store ((std::uint8_t) (c == 'c' ? 50 : c == 'C' ? 75 : 100)); p.repeats[i].store ((std::uint8_t) (c == 'r' ? 2 : c == 't' ? 3 : 1)); p.slide[i].store (c == 'h' ? 1 : 0);
            if (i < notes) { const char d = g.notes[i]; p.row[i].store ((std::uint8_t) (d >= '0' && d <= '9' ? d - '0' : d >= 'a' && d <= 'e' ? d - 'a' + 10 : 0)); }
        }
    }

    // the window's values in the machine's own units
    inline Pars toPars (const float* v, double bpm)
    {
        Pars p;
        p.hard = v[pHammer] / 100.0; p.drop = v[pDrop]; p.stiff = v[pSpring] / 100.0; p.decay = v[pDecay];
        p.floorAt = v[pFloor] < 2.0f ? kFar : 1.74 * (1.0 - v[pFloor] / 100.0);
        p.growl = v[pGrowl] / 100.0; p.hold = v[pHold] / 100.0; p.drive = 1.0 + 3.0 * v[pDrive] / 100.0; p.fold = v[pFold] / 100.0; p.clip = v[pClip] / 100.0;
        const int hang = (int) (v[pHang] + 0.5f), go = (int) (v[pLetGo] + 0.5f), sync = (int) (v[pFallSync] + 0.5f);
        p.body = hang < 4 ? hang : (int) iron; p.stack = hang == 4 ? 2 : hang == 5 ? 3 : 1;
        p.ground = (int) (v[pOver] + 0.5f); p.fall = go > 0; p.fallKind = go > 0 ? go - 1 : 0; p.growlKind = (int) (v[pGrowlKind] + 0.5f);
        static const double beats[5] = { 0, 0.5, 1, 2, 4 };
        p.beat = sync == 0 ? v[pFallTime] * 0.001 : std::clamp (beats[std::clamp (sync, 0, 4)] * 60.0 / std::max (20.0, bpm), 0.1, 12.0);
        p.heft = v[pHeft] / 100.0; p.settle = v[pSettle] * 0.001; p.click = v[pClick] / 100.0; p.frame = v[pFrame] / 100.0;
        p.rubble = v[pRubble] / 100.0; p.twang = v[pCoils] / 100.0; p.vary = v[pVary] / 100.0; p.catchIt = v[pCatch] > 0.5f;
        return p;
    }

    // ---------- a pattern as a MIDI file
    constexpr int kFallTime = 22;   // controller: how much of its fall the next hit has (127: all of it). Only a falling weight reads it
    // how early a step starts, in quarter notes (Dsp::setTransport says the same)
    inline double midiLead (const float* v, double bpm) { const auto p = toPars (v, bpm); return p.fall && p.fallKind != 3 ? p.beat * bpm / 60.0 : 0.0; }
    inline void midiEdit (sk::steps::Hit& h, double lead)
    {
        h.porta = h.slide;                                                             // (a slide without Glide)
        if (lead > 0.0 && h.early < 0.995 * lead) { h.cc = kFallTime; h.ccValue = std::clamp ((int) std::lround (127.0 * h.early / lead), 0, 127); }   // (steps close together: a shorter fall)
    }
}
