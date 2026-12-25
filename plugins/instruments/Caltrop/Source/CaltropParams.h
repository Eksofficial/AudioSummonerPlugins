#pragma once

// Caltrop's controls, presets and help. The dials of the window come first (Bend and Wash share a place), then its buttons, then the drawer.

#include "SkParams.h"
#include "SkScatter.h"
#include "SkSteps.h"
#include "CaltropMachine.h"

namespace clt
{
    enum Param
    {
        pTip = 0, pSpot, pTune, pBend, pWash, pRing, pLoose, pGap, pSmooth, pDrive, pYard,      // the dials
        pUnder, pThings, pRoll, pRate,                                                           // the buttons and the wheel
        pPress, pBody, pRattle, pYardTime, pWidth,                                               // the drawer
        pVelocity, pTakes, pVary, pVolume,
        pHexKind, pHex, pCut, pReso,                                                             // after the machine: one effect with one dial, the low cut
        pRow2, pRow3, pRowChannels,                                                              // the second and third row of the steps (0.3.0)
        pRandom, pRandomEnd = pRandom + 11,                                                    // a random amount for each dial, in the order of kDials
        kNumParams = pRandomEnd
    };
    constexpr int kNumDials = 11;
    inline constexpr int kDials[kNumDials] = { pTip, pSpot, pTune, pBend, pWash, pRing, pLoose, pGap, pSmooth, pDrive, pYard };

    inline const char* const kUnderNames[] = { "Skin", "Bronze", "Iron", "Glass", "Bone", "Six irons", "Analog", "Slap", "FM", "Noise", "Nine", "XOR", "Grains" };
    inline const char* const kLooseNames[] = { "None", "Gut", "Caltrops", "Teeth", "Coins", "Sand" };
    inline const char* const kRollNames[] = { "Off", "Flam", "Drag", "Bounce", "Ratchet", "Shake" };
    inline const char* const kRateNames[] = { "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32", "1/32 T", "1/64" };
    inline constexpr double kRates[8] = { 4, 8, 12, 16, 24, 32, 48, 64 };
    inline const char* const kTakeNames[] = { "New each hit", "The same", "Eight in turn" };
    inline const char* const kHexNames[] = { "Off", "Ring", "Comb", "Shards", "Rust" };
    inline const char* const kPadNames[] = { "Shut", "Half open", "Open", "Foot" };

    inline const sk::ParamInfo kParams[kNumParams] = {
        sk::cont ("tip", "Tip", 0, 100, 1, 55, 0, "%"),
        sk::cont ("spot", "Spot", 0, 100, 1, 35, 0, "%"),
        sk::cont ("tune", "Tune", -24, 24, 0.01f, 0, 2, "st"),
        sk::cont ("bend", "Bend", 0, 24, 0.1f, 4, 1, "st"),
        sk::cont ("wash", "Wash", 0, 100, 1, 50, 0, "%"),
        sk::cont ("ring", "Ring", 0, 100, 1, 42, 0, "%"),
        sk::cont ("loose", "Loose", 0, 100, 1, 75, 0, "%"),
        sk::cont ("gap", "Gap", 0, 100, 1, 50, 0, "%"),
        sk::cont ("smooth", "Smooth", 0, 100, 1, 40, 0, "%"),
        sk::cont ("drive", "Drive", 0, 100, 1, 20, 0, "%"),
        sk::cont ("yard", "Yard", 0, 100, 1, 12, 0, "%"),
        sk::choice ("under", "Under", kUnderNames, 0),
        sk::choice ("things", "Loose things", kLooseNames, 1),
        sk::choice ("roll", "Roll", kRollNames, 0),
        sk::choice ("rate", "Roll speed", kRateNames, 3),
        sk::cont ("press", "Press", 0, 100, 1, 50, 0, "%"),
        sk::cont ("body", "Body", 0, 100, 1, 42, 0, "%"),
        sk::cont ("rattle", "Rattle", 0, 200, 1, 100, 0, "%"),
        sk::cont ("yardtime", "Yard length", 0.2f, 4, 0.1f, 0.7f, 1, "s", 1.0f),
        sk::cont ("width", "Width", 0, 100, 1, 50, 0, "%"),
        sk::cont ("velocity", "Velocity", 0, 100, 1, 80, 0, "%"),
        sk::choice ("takes", "Takes", kTakeNames, 0),
        sk::cont ("vary", "Vary", 0, 100, 1, 15, 0, "%"),
        sk::cont ("volume", "Volume", -24, 12, 0.1f, 0, 1, "dB"),
        sk::choice ("hexkind", "Hex kind", kHexNames, 0),
        sk::cont ("hex", "Hex", 0, 100, 1, 0, 0, "%"),
        sk::cont ("lowcut", "Low cut", 20, 12000, 1, 20, 0, "Hz", 600.0f),
        sk::cont ("reso", "Low cut peak", 0, 100, 1, 0, 0, "%"),
        sk::cont ("row2", "Row 2 level", -24, 6, 0.1f, 0, 1, "dB"),
        sk::cont ("row3", "Row 3 level", -24, 6, 0.1f, 0, 1, "dB"),
        sk::toggle ("rowchannels", "Channels play rows", false),
        sk::scatter::amount ("tiprnd", "Tip random"),
        sk::scatter::amount ("spotrnd", "Spot random"),
        sk::scatter::amount ("tunernd", "Tune random"),
        sk::scatter::amount ("bendrnd", "Bend random"),
        sk::scatter::amount ("washrnd", "Wash random"),
        sk::scatter::amount ("ringrnd", "Ring random"),
        sk::scatter::amount ("loosernd", "Loose random"),
        sk::scatter::amount ("gaprnd", "Gap random"),
        sk::scatter::amount ("smoothrnd", "Smooth random"),
        sk::scatter::amount ("drivernd", "Drive random"),
        sk::scatter::amount ("yardrnd", "Yard random"),
    };

    inline const char* help (int i)
    {
        switch (i)
        {
            case pTip:       return "The tip of the sticks: soft and round at 0, hard and thin at 100.";
            case pSpot:      return "Where the sticks land: the middle at 0, the edge at 100. You can also hit the drum itself anywhere.";
            case pTune:      return "Tunes what is struck, in semitones.";
            case pBend:      return "How far the pitch starts above its note and falls, in semitones. On metal this dial is Wash.";
            case pWash:      return "How much a hard hit on metal spreads up into a wash. On a skin, glass or bone this dial is Bend.";
            case pRing:      return "How long what is struck rings when the lid is off it.";
            case pLoose:     return "How many loose things lie on it, and how lightly they fly.";
            case pGap:       return "How far the lid opens when you strike Open or Half open. Pull the lever while it rings.";
            case pSmooth:    return "Listens to the harsh band and turns down only what sticks out of it.";
            case pDrive:     return "Saturation: thicker and louder.";
            case pYard:      return "A short open-air tail round the machine.";
            case pUnder:     return "What is struck. Machines: a skin, bronze, iron, glass, bone, six tuned irons. Circuits: Analog, Slap (hands), FM, Noise, Nine (a coarse old hat), XOR and Grains. The lid chokes every one of them. On a circuit, Tip is the brightness and Spot the character.";
            case pThings:    return "What lies loose on it: gut strings, caltrops, teeth, coins or sand. They jump and rattle for real.";
            case pRoll:      return "What one key plays: one hit, a flam, a drag, a stick left to bounce, a ratchet or a shake for as long as the key is down.";
            case pRate:      return "The speed of a roll, in beats of the host. You can also drag the wheel.";
            case pPress:     return "How hard the lid is pressed down when it is shut: more is shorter and drier.";
            case pBody:      return "How much of the low body you hear under the rattle and the metal.";
            case pRattle:    return "The level of the loose things and of the hiss they make.";
            case pYardTime:  return "How long the yard takes to fall silent.";
            case pWidth:     return "How wide the rattle, the wash and the yard spread. The strike itself stays in the middle.";
            case pVelocity:  return "How much a key's velocity changes the hit.";
            case pTakes:     return "New each hit: every hit differs. The same: the rattle falls alike each time. Eight in turn: eight takes, round and round.";
            case pVary:      return "How much hits differ in strength, tip and spot, like a hand.";
            case pVolume:    return "Level, before the limiter that keeps the output under 0 dB.";
            case pRow2:      return "How loud the second row of the steps is. Its sound is chosen from the Row button over the steps.";
            case pRow3:      return "How loud the third row of the steps is. Its sound is chosen from the Row button over the steps.";
            case pRowChannels: return "On: MIDI channels 1, 2 and 3 play the three rows. Off: every channel plays the sound of this window.";
            case pHexKind:   return "One effect after the machine. Ring: a bell-like ring modulator. Comb: a tuned echo that sings. Shards: folded and rung like scrap. Rust: fewer samples and fewer steps.";
            case pHex:       return "How deep the hex goes. At 0 it is off.";
            case pCut:       return "Cuts what lies under this pitch, before the yard. At 20 Hz it is off.";
            case pReso:      return "A peak right at the low cut: turn it up and sweep the cut.";
            default:         return i >= pRandom && i < pRandomEnd ? "How far each hit may move this dial by itself, either way, for that hit only. You can also right-drag the dial." : "";
        }
    }

    // metal is struck and washes; a skin, glass and bone bend
    inline bool isMetal (int under) { return under == bronze || under == iron || under == sixIrons; }

    // ---------- presets ----------
    struct Extra { int pad, kind; };   // the pad it is meant for (0 shut, 1 half, 2 open); 0 a snare, 1 a hat, 2 a roll or a shaker

    // (values in the window's units; the first sixteen are the sounds of the browser preview)
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> v = []
        {
            std::vector<sk::Preset> all = {
            { "War snare",     {} },   // (what the controls start at)
            { "Tight snare",   { { pTip, 72 }, { pSpot, 45 }, { pTune, 5 }, { pBend, 6 }, { pRing, 30 }, { pLoose, 85 }, { pPress, 6 }, { pBody, 45 }, { pRattle, 110 }, { pVolume, -1.1f } } },
            { "Strewn iron",   { { pThings, 2 }, { pTip, 60 }, { pSpot, 30 }, { pTune, -2 }, { pBend, 5 }, { pRing, 45 }, { pLoose, 70 }, { pGap, 70 }, { pBody, 40 }, { pSmooth, 55 }, { pYard, 15 }, { pVolume, 1.2f } } },
            { "Tooth drum",    { { pThings, 3 }, { pTip, 50 }, { pSpot, 20 }, { pTune, -5 }, { pBend, 7 }, { pRing, 50 }, { pLoose, 100 }, { pGap, 80 }, { pBody, 40 }, { pRattle, 150 }, { pDrive, 30 }, { pVolume, .4f } } },
            { "Sand drum",     { { pThings, 5 }, { pTip, 30 }, { pSpot, 50 }, { pTune, 2 }, { pBend, 2 }, { pRing, 35 }, { pLoose, 80 }, { pGap, 60 }, { pBody, 35 }, { pYard, 20 }, { pVolume, 1.2f } } },
            { "Bone snap",     { { pUnder, 4 }, { pTip, 75 }, { pSpot, 60 }, { pTune, 3 }, { pBend, 3 }, { pRing, 40 }, { pLoose, 80 }, { pPress, 20 }, { pSmooth, 50 }, { pYard, 10 }, { pVolume, -1.7f } } },
            { "Three hands",   { { pUnder, 4 }, { pThings, 5 }, { pTip, 55 }, { pSpot, 50 }, { pTune, -3 }, { pBend, 3 }, { pRing, 45 }, { pLoose, 100 }, { pGap, 70 }, { pRoll, 2 }, { pRattle, 160 }, { pYard, 30 }, { pYardTime, .6f }, { pVolume, -3 } } },
            { "Glass snare",   { { pUnder, 3 }, { pTip, 50 }, { pSpot, 30 }, { pTune, -9 }, { pBend, 3 }, { pRing, 35 }, { pLoose, 90 }, { pGap, 40 }, { pBody, 80 }, { pSmooth, 55 }, { pYard, 25 }, { pVolume, -5.7f } } },
            { "Plate hats",    { { pUnder, 1 }, { pThings, 0 }, { pTip, 85 }, { pSpot, 90 }, { pRing, 47 }, { pGap, 60 }, { pBend, 0 }, { pSmooth, 45 }, { pVolume, -4.6f } } },
            { "Sizzle hats",   { { pUnder, 1 }, { pThings, 2 }, { pTip, 70 }, { pSpot, 80 }, { pRing, 50 }, { pLoose, 30 }, { pGap, 50 }, { pBend, 0 }, { pSmooth, 55 }, { pRattle, 60 }, { pVolume, -5 } } },
            { "Six irons",     { { pUnder, 5 }, { pThings, 0 }, { pTip, 80 }, { pSpot, 80 }, { pRing, 50 }, { pGap, 60 }, { pBend, 0 }, { pSmooth, 35 }, { pVolume, -7.1f } } },
            { "Iron hats",     { { pUnder, 2 }, { pThings, 5 }, { pTip, 75 }, { pSpot, 80 }, { pTune, 5 }, { pRing, 40 }, { pLoose, 50 }, { pGap, 50 }, { pBend, 0 }, { pSmooth, 50 }, { pDrive, 35 }, { pVolume, -5.2f } } },
            { "Glass hats",    { { pUnder, 3 }, { pThings, 4 }, { pTip, 85 }, { pSpot, 90 }, { pTune, 7 }, { pRing, 45 }, { pLoose, 35 }, { pGap, 60 }, { pBend, 0 }, { pSmooth, 60 }, { pYard, 10 }, { pRattle, 70 }, { pVolume, -6.4f } } },
            { "Trap roll",     { { pUnder, 1 }, { pThings, 5 }, { pTip, 90 }, { pSpot, 90 }, { pTune, 3 }, { pRing, 40 }, { pLoose, 40 }, { pPress, 70 }, { pBend, 0 }, { pSmooth, 45 }, { pRoll, 4 }, { pRate, 5 }, { pVolume, -10.2f } } },
            { "Falling stick", { { pUnder, 2 }, { pThings, 2 }, { pTip, 72 }, { pSpot, 80 }, { pTune, 7 }, { pRing, 12 }, { pLoose, 40 }, { pGap, 70 }, { pBend, 0 }, { pSmooth, 60 }, { pRoll, 3 }, { pRate, 1 }, { pYard, 25 }, { pVolume, 1.2f } } },
            { "Sand shaker",   { { pUnder, 4 }, { pThings, 5 }, { pTip, 50 }, { pLoose, 90 }, { pGap, 100 }, { pBend, 0 }, { pRoll, 5 }, { pRattle, 120 }, { pVolume, -1.9f } } },
            // made for the plugin
            { "Brush and hide", { { pThings, 5 }, { pTip, 12 }, { pSpot, 70 }, { pTune, 1 }, { pBend, 1 }, { pRing, 25 }, { pLoose, 100 }, { pGap, 20 }, { pBody, 30 }, { pRattle, 130 }, { pSmooth, 50 }, { pYard, 18 }, { pVary, 35 }, { pVolume, 3 } } },
            { "Marching iron",  { { pThings, 2 }, { pRoll, 1 }, { pTip, 80 }, { pSpot, 40 }, { pTune, 3 }, { pBend, 5 }, { pRing, 38 }, { pLoose, 90 }, { pGap, 40 }, { pDrive, 40 }, { pSmooth, 60 }, { pYard, 30 }, { pYardTime, 1.1f }, { pVolume, -2 } } },
            { "Wet gate",       { { pUnder, 2 }, { pTip, 45 }, { pSpot, 25 }, { pTune, -8 }, { pBend, 0 }, { pRing, 20 }, { pLoose, 95 }, { pGap, 45 }, { pBody, 90 }, { pDrive, 45 }, { pSmooth, 60 }, { pYard, 70 }, { pYardTime, .5f }, { pWidth, 75 }, { pVolume, -3.5f } } },
            { "Cinder ride",    { { pUnder, 1 }, { pThings, 0 }, { pTip, 78 }, { pSpot, 25 }, { pTune, -4 }, { pBend, 0 }, { pRing, 66 }, { pGap, 100 }, { pWash, 80 }, { pBody, 70 }, { pSmooth, 60 }, { pVary, 30 }, { pWidth, 65 }, { pVolume, -10 } } },
            { "Broken crash",   { { pUnder, 1 }, { pThings, 2 }, { pTip, 55 }, { pSpot, 100 }, { pTune, -2 }, { pBend, 0 }, { pRing, 62 }, { pLoose, 60 }, { pGap, 90 }, { pWash, 100 }, { pDrive, 50 }, { pSmooth, 70 }, { pYard, 20 }, { pWidth, 80 }, { pVolume, -5 } } },
            { "Frost tick",     { { pUnder, 3 }, { pThings, 0 }, { pTip, 95 }, { pSpot, 100 }, { pTune, 10 }, { pBend, 0 }, { pRing, 28 }, { pGap, 40 }, { pPress, 85 }, { pSmooth, 55 }, { pYard, 35 }, { pYardTime, 1.4f }, { pVary, 30 }, { pVolume, 4.5f } } },
            { "Knucklebones",   { { pUnder, 4 }, { pThings, 3 }, { pTip, 70 }, { pSpot, 55 }, { pTune, 2 }, { pBend, 2 }, { pRing, 45 }, { pLoose, 100 }, { pGap, 80 }, { pRoll, 4 }, { pRate, 3 }, { pRattle, 160 }, { pSmooth, 45 }, { pYard, 12 }, { pVary, 45 }, { pVolume, -2.5f } } },
            { "Tithe box",      { { pUnder, 2 }, { pThings, 4 }, { pTip, 50 }, { pTune, 4 }, { pBend, 0 }, { pRing, 15 }, { pLoose, 80 }, { pGap, 100 }, { pRoll, 5 }, { pRate, 3 }, { pRattle, 130 }, { pSmooth, 60 }, { pWidth, 70 }, { pVolume, 0 } } },
            // the circuits (0.2.0)
            { "Night watch",    { { pUnder, 6 }, { pThings, 0 }, { pTip, 55 }, { pSpot, 45 }, { pTune, 0 }, { pBend, 7 }, { pRing, 42 }, { pBody, 60 }, { pVolume, -1.0f } } },
            { "Hollow snare",   { { pUnder, 6 }, { pThings, 1 }, { pTip, 70 }, { pSpot, 70 }, { pTune, 3 }, { pBend, 5 }, { pRing, 38 }, { pLoose, 50 }, { pGap, 60 }, { pDrive, 45 }, { pVolume, -0.6f } } },
            { "Four hands",     { { pUnder, 7 }, { pThings, 0 }, { pTip, 45 }, { pSpot, 40 }, { pTune, 0 }, { pBend, 0 }, { pRing, 45 }, { pYard, 20 }, { pYardTime, .6f }, { pVary, 30 }, { pWidth, 70 }, { pVolume, 5.6f } } },
            { "Bell of wires",  { { pUnder, 8 }, { pThings, 0 }, { pTip, 40 }, { pSpot, 62 }, { pTune, 7 }, { pBend, 1 }, { pRing, 62 }, { pGap, 80 }, { pYard, 15 }, { pVolume, -7.0f } } },
            { "Tin serpent",    { { pUnder, 8 }, { pThings, 3 }, { pTip, 75 }, { pSpot, 85 }, { pTune, -7 }, { pBend, 12 }, { pRing, 45 }, { pLoose, 60 }, { pDrive, 40 }, { pHexKind, 3 }, { pHex, 35 }, { pVolume, -11.8f } } },
            { "Steam valve",    { { pUnder, 9 }, { pThings, 0 }, { pTip, 78 }, { pSpot, 30 }, { pTune, 0 }, { pBend, 10 }, { pRing, 40 }, { pGap, 70 }, { pVolume, 1.0f } } },
            { "Whistling pipe", { { pUnder, 9 }, { pThings, 5 }, { pTip, 55 }, { pSpot, 92 }, { pTune, 0 }, { pBend, 18 }, { pRing, 48 }, { pLoose, 40 }, { pYard, 25 }, { pVolume, -7.2f } } },
            { "Nine hats",      { { pUnder, 10 }, { pThings, 0 }, { pTip, 55 }, { pSpot, 45 }, { pTune, 0 }, { pBend, 0 }, { pRing, 50 }, { pGap, 60 }, { pSmooth, 30 }, { pVolume, 5.0f } } },
            { "Nine ratchet",   { { pUnder, 10 }, { pThings, 0 }, { pTip, 75 }, { pSpot, 25 }, { pTune, 4 }, { pBend, 0 }, { pRing, 40 }, { pPress, 65 }, { pRoll, 4 }, { pRate, 5 }, { pVolume, 5.5f } } },
            { "Broken gate",    { { pUnder, 11 }, { pThings, 2 }, { pTip, 60 }, { pSpot, 37 }, { pTune, -3 }, { pBend, 9 }, { pRing, 42 }, { pLoose, 40 }, { pDrive, 30 }, { pVolume, -3.6f } } },
            { "XOR hats",       { { pUnder, 11 }, { pThings, 0 }, { pTip, 90 }, { pSpot, 80 }, { pTune, 19 }, { pBend, 0 }, { pRing, 44 }, { pGap, 55 }, { pSmooth, 50 }, { pCut, 3800 }, { pReso, 25 }, { pVolume, 3.4f } } },
            { "Swarm",          { { pUnder, 12 }, { pThings, 0 }, { pTip, 70 }, { pSpot, 55 }, { pTune, 0 }, { pBend, 5 }, { pRing, 60 }, { pGap, 90 }, { pWidth, 85 }, { pYard, 18 }, { pVolume, 0.7f } } },
            { "Rusted skin",    { { pThings, 1 }, { pTip, 60 }, { pSpot, 35 }, { pTune, 0 }, { pBend, 6 }, { pRing, 40 }, { pDrive, 40 }, { pHexKind, 4 }, { pHex, 55 }, { pVolume, -1.4f } } },
            { "Combed bronze",  { { pUnder, 1 }, { pThings, 0 }, { pTip, 75 }, { pSpot, 80 }, { pTune, 0 }, { pBend, 0 }, { pRing, 48 }, { pGap, 60 }, { pHexKind, 2 }, { pHex, 62 }, { pCut, 1500 }, { pReso, 30 }, { pVolume, -5.0f } } },
            };
            // the other presets were made from these
            for (size_t i = 1; i < all.size(); ++i)
                for (const auto& b : { std::pair<int, float> { pYard, 0.0f }, { pYardTime, 1.0f }, { pBody, 60.0f } })
                    if (std::none_of (all[i].values.begin(), all[i].values.end(), [&b] (const auto& q) { return q.first == b.first; })) all[i].values.push_back (b);
            return all;
        }();
        return v;
    }
    constexpr int kNumPresets = 38;
    inline Extra presetExtra (int i)
    {
        static const Extra e[kNumPresets] = { { 2, 0 }, { 0, 0 }, { 2, 0 }, { 2, 0 }, { 1, 0 }, { 0, 0 }, { 1, 0 }, { 2, 0 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 1 }, { 0, 2 }, { 2, 2 }, { 2, 2 },
                                              { 1, 0 }, { 2, 0 }, { 2, 0 }, { 2, 1 }, { 2, 1 }, { 0, 1 }, { 2, 2 }, { 2, 2 },
                                              { 2, 0 }, { 2, 0 }, { 2, 0 }, { 2, 0 }, { 2, 0 }, { 0, 1 }, { 2, 0 }, { 0, 1 }, { 0, 2 }, { 2, 0 }, { 0, 1 }, { 2, 0 }, { 2, 0 }, { 2, 1 } };
        return i >= 0 && i < kNumPresets ? e[i] : Extra { 2, 0 };
    }

    // ---------- each preset's own pattern ----------
    // Row 1 plays the preset; rows 2 and 3 play their own sounds (Plate hats and Sand shaker unless changed). . rest, O hard, o plain, - soft,
    // c by chance, C hard and mostly, r twice, t three times, m the lid the other way, M the same and hard.
    struct Groove { const char* row[3]; };
    inline const Groove& presetGroove (int i)
    {
        static const Groove g[kNumPresets] = {
            { "....O.......O...", "o.o.o.o.o.o.o.o.", "" },
            { "....O..-.-..O..-", "oooomo-ooooorooo", "" },
            { "....O.....c.O...", "..o...o...o...o.", "..o...o...o..co." },
            { "O..o..O...o.O.c.", "", "" },
            { "....O.......O..c", "", "o-o-o-o-o-o-o-o-" },
            { "........O.......", "o..o..o.o..o.to.", "" },
            { "....O.......O...........O...O.C.", "o.o.o.o.o.o.o.m.o.o.o.o.o.o.orrr", "" },
            { "....O......-O...", "..o...o...o...o.", "" },
            { "o-o-o-o-o-o-o-m-", "", "" },
            { "..O...O...O...M.", "", "o...o...o...o..." },
            { "O..o..o..O..o.o.", "", "" },
            { "o.ooo.ooo.ooo.mo", "", "" },
            { "..o.o...o.o...c.o...o.c.o...mcc.", "", "" },
            { "oooooorooooooott", "", "" },
            { "........O.......C..............c", "", "" },
            { "OoooOoooOoooOooo", "", "" },
            { "o-O-o-O-o-O-ooO-", "", "" },
            { "O..OO.o.O..OOoOo", "", "" },
            { "....O..c....O.o.", "o.o.o.o.o.o.o.o.", "" },
            { "O...o...o.c.o...", "", "" },
            { "O...............O...........C...", "", "" },
            { "..o...o..co...oc", "", "" },
            { "......o.......C.....c.....o...O.", "", "" },
            { "..O...O...O...Oo", "", "" },
            { "....O.......O...", "O.o.O.o.O.o.O.om", "" },
            { "........O...............O.....-C", "o.oro.o.o.oro.oto.oro.o.o.o.m.o.", "" },
            { "....O..o....O...", "..o...o...o...m.", "c.c.c.c.c.c.c.c." },
            { "O.....o...O...c.", "", "" },
            { "O..C..o...O..c..", "", "" },
            { "......O.......Oc", "", "" },
            { "O.......c...o...........C.......", "", "" },
            { "o.o-o.m-o.o-o.mc", "", "" },
            { "..o...r...o..ttt", "", "" },
            { "....O..O.-..O.c.", "o..oo..oo..oo.o.", "" },
            { "..m...m...m...mc", "", "" },
            { "O.......o.....C.", "", "" },
            { "O.....O.....O...O.O.....c.......", "", "..o...o...o...o...o...o...o...o." },
            { "o..o..o.m..o..c.", "", "" },
        };
        return g[std::clamp (i, 0, kNumPresets - 1)];
    }

    // the window's values in the machine's own units
    inline Pars toPars (const float* v, double bpm)
    {
        auto pick = [v] (int i, int n) { return std::clamp ((int) (v[i] + 0.5f), 0, n - 1); };
        Pars p;
        p.under = pick (pUnder, kNumUnder); p.loose = pick (pThings, kNumLoose); p.roll = pick (pRoll, kNumRolls);
        p.tip = v[pTip] / 100.0; p.spot = v[pSpot] / 100.0; p.tune = v[pTune]; p.bend = isMetal (p.under) ? 0.0 : (double) v[pBend]; p.wash = v[pWash] / 100.0; p.ring = v[pRing] / 100.0;
        p.amount = v[pLoose] / 100.0; p.gap = v[pGap] / 100.0; p.smooth = v[pSmooth] / 100.0; p.drive = v[pDrive] / 100.0;
        p.rate = kRates[pick (pRate, 8)]; p.bpm = std::clamp (bpm, 20.0, 400.0);
        p.shut = v[pPress] / 100.0; p.low = v[pBody] / 100.0; p.noise = v[pRattle] / 100.0; p.vary = v[pVary] / 100.0;
        return p;
    }

    // which pad a key plays, and how far it tunes the machine: one octave of pads, then an octave each of shut, half open and open
    struct Pad { int how; double tune; };
    inline Pad padOf (int note)
    {
        if (note < 36) return { shut, std::max (-24.0, (double) (note - 36)) };
        if (note < 48) { static const int m[12] = { asItIs, rim, open, half, open, half, shut, half, foot, half, open, asItIs }; return { m[note - 36], 0.0 }; }
        if (note < 60) return { shut, (double) (note - 48) };
        if (note < 72) return { half, (double) (note - 60) };
        return { open, std::min (24.0, (double) (note - 72)) };
    }
    // what a marked step of the sequencer plays: open where the row is shut, shut where it is open
    inline int otherLid (int how) { return how == open || how == rim ? (int) shut : (int) open; }
    // and the key that plays a pad of the window
    inline int keyOf (int pad) { static const int k[4] = { 42, 41, 38, 44 }; return k[std::clamp (pad, 0, 3)]; }

    // a preset's own pattern, over whatever is there (the rows' sounds stay)
    inline void showOff (sk::steps::Pattern& p, int preset)
    {
        preset = std::clamp (preset, 0, kNumPresets - 1); const auto& g = presetGroove (preset); const int n = (int) std::char_traits<char>::length (g.row[0]);
        p.clear(); p.length.store (n); p.rate.store (3); p.swing.store (0); p.note.store (keyOf (presetExtra (preset).pad)); p.keyChosen.store (false);
        for (int r = 0; r < 3; ++r) for (int i = 0; i < n && i < sk::steps::kMax && g.row[r][i] != 0; ++i)
        {
            const char c = g.row[r][i]; if (c == '.') continue; const int k = sk::steps::Pattern::cell (r, i);
            p.on[k].store (1); p.mark[k].store (c == 'm' || c == 'M' ? 1 : 0); p.velocity[k].store ((std::uint8_t) (c == 'O' || c == 'M' ? 122 : c == 'C' ? 112 : c == '-' ? 58 : 92));
            p.chance[k].store ((std::uint8_t) (c == 'c' ? 50 : c == 'C' ? 75 : 100)); p.repeats[k].store ((std::uint8_t) (c == 'r' ? 2 : c == 't' ? 3 : 1));
        }
    }
}
