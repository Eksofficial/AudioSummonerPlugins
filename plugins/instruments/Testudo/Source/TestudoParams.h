#pragma once

// Testudo's controls, presets, keys and help. Every shield has seven settings of its own (at() finds them); the rest is shared by the wall.

#include "SkParams.h"
#include "SkScatter.h"
#include "SkSteps.h"
#include "TestudoMachine.h"

namespace tst
{
    enum One_ { oWall = 0, oWith, oHands, oSpread, oTune, oBend, oRing, kNumOne };                 // what a shield has
    enum Param
    {
        pSpot = kShields * kNumOne, pSmooth, pDrive, pYard, pShut,                                 // the dials on the right
        pYardTime, pWidth,                                                                         // the drawer
        pVelocity, pTakes, pVary, pVolume,
        pSwell, pSwellTime, pSwellSpeed,                                                           // (0.2.0; at the end, so that older projects keep theirs)
        pRandom, pRandomEnd = pRandom + 10,                                                    // a random amount for each dial, in the order of kDials
        kNumParams = pRandomEnd
    };
    constexpr int kNumDials = 10;
    inline constexpr int kDials[kNumDials] = { oHands, oSpread, oTune, oBend, oRing, pSpot, pSmooth, pDrive, pYard, pShut };
    constexpr int at (int shield, int what) { return shield * kNumOne + what; }

    inline const char* const kWallNames[] = { "Palms", "Hide", "Bronze", "Oak", "Iron", "Shell" };
    inline const char* const kWithNames[] = { "Palm", "Fist", "Stick", "Felt", "Blade" };
    inline const char* const kSwellNames[] = { "Off", "Grows", "Steady", "Fades" };
    inline const char* const kTakeNames[] = { "New each hit", "The same", "Eight in turn" };

    // (what the controls start at is the first preset, Whole kit: a clap, three toms and a crash)
#define TST_SHIELD(n, wall, by, hands, tune, bend, ring) \
        sk::choice ("s" n "wall", "Shield " n " wall", kWallNames, wall), sk::choice ("s" n "with", "Shield " n " with", kWithNames, by), \
        sk::cont ("s" n "hands", "Shield " n " hands", 1, 12, 1, hands, 0, ""), sk::cont ("s" n "spread", "Shield " n " spread", -100, 100, 1, 30, 0, "%"), \
        sk::cont ("s" n "tune", "Shield " n " tune", -24, 24, 0.01f, tune, 2, "st"), sk::cont ("s" n "bend", "Shield " n " bend or wash", 0, 100, 1, bend, 0, "%"), sk::cont ("s" n "ring", "Shield " n " ring", 0, 100, 1, ring, 0, "%")
    inline const sk::ParamInfo kParams[kNumParams] = {
        TST_SHIELD ("1", palms, palm, 6, -2, 30, 45),
        TST_SHIELD ("2", hide, stick, 1, 0, 30, 48),
        TST_SHIELD ("3", hide, stick, 1, 0, 30, 48),
        TST_SHIELD ("4", hide, stick, 1, 0, 30, 48),
        TST_SHIELD ("5", bronze, stick, 1, 5, 50, 45),
        sk::cont ("spot", "Spot", 0, 100, 1, 35, 0, "%"),
        sk::cont ("smooth", "Smooth", 0, 100, 1, 40, 0, "%"),
        sk::cont ("drive", "Drive", 0, 100, 1, 15, 0, "%"),
        sk::cont ("yard", "Yard", 0, 100, 1, 22, 0, "%"),
        sk::cont ("shut", "Shut", 0, 100, 1, 0, 0, "%"),
        sk::cont ("yardtime", "Yard length", 0.2f, 4, 0.1f, 0.9f, 1, "s", 1.0f),
        sk::cont ("width", "Width", 0, 100, 1, 70, 0, "%"),
        sk::cont ("velocity", "Velocity", 0, 100, 1, 80, 0, "%"),
        sk::choice ("takes", "Takes", kTakeNames, 0),
        sk::cont ("vary", "Vary", 0, 100, 1, 15, 0, "%"),
        sk::cont ("volume", "Volume", -24, 12, 0.1f, -1.6f, 1, "dB"),
        sk::choice ("swell", "Swell", kSwellNames, 0),
        sk::cont ("swelltime", "Swell time", 0.2f, 8, 0.01f, 1.5f, 2, "s", 1.6f),
        sk::cont ("swellspeed", "Swell speed", 4, 40, 1, 16, 0, "/s", 16),
        sk::scatter::amount ("handsrnd", "Hands random"),
        sk::scatter::amount ("spreadrnd", "Spread random"),
        sk::scatter::amount ("tunernd", "Tune random"),
        sk::scatter::amount ("bendrnd", "Bend random"),
        sk::scatter::amount ("ringrnd", "Ring random"),
        sk::scatter::amount ("spotrnd", "Spot random"),
        sk::scatter::amount ("smoothrnd", "Smooth random"),
        sk::scatter::amount ("drivernd", "Drive random"),
        sk::scatter::amount ("yardrnd", "Yard random"),
        sk::scatter::amount ("shutrnd", "Shut random"),
    };
#undef TST_SHIELD

    inline const char* help (int i)
    {
        if (i < pSpot)
            switch (i % kNumOne)
            {
                case oWall:   return "What the shield is made of: palms clap, hide makes toms, bronze makes cymbals; oak, iron and shell go further.";
                case oWith:   return "What strikes it: a palm, a fist, a stick, a felt beater or a blade.";
                case oHands:  return "How many hands strike it, one to twelve.";
                case oSpread: return "How the hands land. To the right a crowd, all inside this time. To the left in order, this far apart and growing louder.";
                case oTune:   return "Tunes the shield, in semitones.";
                case oBend:   return "On hide, oak and shell: how far the pitch falls after a hit. On bronze and iron this dial is Wash: how much a hard hit spreads up into noise.";
                default:      return "How long the shield rings.";
            }
        switch (i)
        {
            case pSpot:      return "Where the hands land: the middle at 0, the edge at 100.";
            case pSmooth:    return "Listens to the harsh band and turns down only what sticks out of it.";
            case pDrive:     return "Saturation: thicker and louder.";
            case pYard:      return "The sound of the yard round the wall. The roof cuts it off too.";
            case pShut:      return "The roof falls by itself this long after each hit. At 0 it stays up until you pull it, or a step or a key drops it.";
            case pYardTime:  return "How long the yard takes to fall silent.";
            case pWidth:     return "How far apart the shields and the hands stand.";
            case pVelocity:  return "How much a key's velocity changes the hit.";
            case pTakes:     return "New each hit: every hit differs. The same: the hands land alike each time. Eight in turn: eight takes, round and round.";
            case pVary:      return "How much hits differ in strength and spot.";
            case pVolume:    return "Level, before the limiter that keeps the output under 0 dB.";
            case pSwell:      return "While a key is held the hands go on: growing, steady or fading. A step does the same until the next step or the roof. Let go, or drop the roof, to end it.";
            case pSwellTime:  return "How long a swell takes to grow to its full strength, or to fade away.";
            case pSwellSpeed: return "How many times a second the hands land in a swell.";
            default:         return i >= pRandom && i < pRandomEnd ? "How far each hit may move this dial by itself, either way, for that hit only. You can also right-drag the dial." : "";
        }
    }

    // ---------- presets ----------
    struct Step { int step, shield; float strength; bool roof; };                                  // strength 0: only the roof falls there
    struct All { float spot = 30, smooth = 40, drive = 15, shut = 0, yard = 15, yardT = .9f, volume = 0, width = 70, swell = 0, over = 1.5f, speed = 16; };
    struct Made { const char* name; All all; One one[kShields]; std::vector<Step> steps; };

    // (the first sixteen are the sounds of the browser preview, the rest were made for the plugin)
    inline const std::vector<Made>& made()
    {
        static const std::vector<Made> v = []
        {
            std::vector<Made> a;
            auto add = [&a] (const char* name, All all, One one, std::vector<std::pair<int, One>> other, std::vector<Step> st) { Made m; m.name = name; m.all = all; for (auto& q : m.one) q = one; for (const auto& q : other) m.one[q.first] = q.second; m.steps = std::move (st); a.push_back (std::move (m)); };
            //          spot smooth drive shut yard length volume                    wall by hands spread tune bend ring
            add ("Whole kit",     { 35, 40, 15, 0, 22, .9f, -1.6f },  { hide, stick, 1, .3, 0, .3, .48 },  { { 0, { palms, palm, 6, .3, -2, .3, .45 } }, { 4, { bronze, stick, 1, .3, 5, .5, .45 } } }, { { 0, 4, .9f }, { 4, 0, 1 }, { 7, 1, .6f }, { 10, 3, .8f }, { 12, 0, 1 }, { 13, 1, .8f }, { 14, 2, .85f }, { 15, 3, .95f } });
            // claps
            add ("Shield clap",   { 30, 40, 15, 0, 30, .7f, 2.3f },   { palms, palm, 5, .3, 0, .3, .45 },  {}, { { 4, 2, 1 }, { 12, 2, .95f }, { 15, 1, .4f } });
            add ("Tight clap",    { 30, 40, 35, 0, 8, .4f, 3.1f },    { palms, palm, 3, .2, 2, .3, .25 },  {}, { { 4, 2, 1 }, { 7, 1, .4f }, { 12, 2, 1 }, { 14, 1, .5f } });
            add ("Whole legion",  { 30, 40, 15, 0, 50, 1.6f, 2.9f, 100 }, { palms, palm, 12, .72, 0, .3, .6 }, {}, { { 4, 2, 1 }, { 12, 3, 1 } });
            add ("Roof clap",     { 30, 40, 30, 52, 95, 2.2f, 2.3f }, { palms, palm, 8, .35, 0, .3, .6 },  {}, { { 4, 2, 1 }, { 12, 2, 1 } });
            add ("Finger bones",  { 30, 40, 15, 0, 25, .8f, 0.5f },    { palms, stick, 2, .12, 5, .3, .12 }, {}, { { 2, 0, .7f }, { 4, 1, 1 }, { 10, 0, .6f }, { 12, 1, 1 }, { 13, 0, .4f } });
            // toms
            add ("War toms",      { 22, 40, 15, 0, 14, .9f, -3.7f },  { hide, stick, 1, .3, 0, .3, .5 },   {}, { { 0, 4, 1 }, { 3, 3, .8f }, { 6, 2, .9f }, { 8, 1, .9f }, { 10, 2, .8f }, { 11, 3, .7f }, { 12, 0, .9f }, { 13, 1, .8f }, { 14, 3, .95f }, { 15, 4, 1 } });
            add ("Roof toms",     { 25, 40, 35, 40, 90, 2.4f, -5.6f }, { hide, stick, 1, .3, 0, .35, .55 }, {}, { { 0, 4, 1 }, { 4, 1, .9f }, { 6, 1, .8f }, { 8, 2, 1 }, { 10, 3, .9f }, { 12, 4, 1 }, { 14, 4, .9f } });
            add ("Falling toms",  { 8, 40, 25, 0, 20, 1.2f, 6.6f },   { hide, felt, 1, .3, 2, .95, .66 },  {}, { { 0, 0, 1 }, { 3, 1, .9f }, { 6, 2, .95f }, { 9, 3, .9f }, { 12, 4, 1 } });
            add ("Shell drums",   { 35, 40, 15, 0, 20, .8f, -3.4f },  { shell, palm, 1, .3, 0, .5, .5 },   {}, { { 0, 4, 1 }, { 2, 1, .6f }, { 3, 2, .8f }, { 5, 0, .5f }, { 6, 3, .9f }, { 8, 4, .8f }, { 10, 1, .8f }, { 11, 2, .5f }, { 13, 0, .7f }, { 14, 3, .9f } });
            add ("Oak logs",      { 40, 40, 15, 0, 22, .7f, 5.6f },   { oak, felt, 3, -.42, 0, .15, .55 }, { { 0, { oak, felt, 1, -.42, 0, .15, .55 } }, { 1, { oak, felt, 1, -.42, 0, .15, .55 } } }, { { 0, 4, 1 }, { 3, 1, .8f }, { 4, 0, .7f }, { 6, 3, .9f }, { 9, 1, .7f }, { 10, 2, .9f }, { 12, 0, .8f }, { 13, 1, .6f }, { 14, 4, .9f } });
            // cymbals
            add ("Bronze wall",   { 80, 40, 15, 0, 12, 1.2f, -4.5f }, { bronze, stick, 1, .3, 0, .5, .52 }, {}, { { 0, 3, 1 }, { 6, 0, .8f }, { 8, 2, .9f }, { 14, 1, .9f } });
            add ("Long ride",     { 20, 30, 15, 0, 8, .9f, -1.5f },   { bronze, stick, 1, .3, 0, .3, .46 }, {}, { { 0, 4, .9f }, { 2, 4, .6f }, { 4, 4, .85f }, { 6, 4, .55f }, { 7, 4, .4f }, { 8, 4, .9f }, { 10, 4, .6f }, { 12, 4, .85f }, { 14, 4, .6f } });
            add ("Shut crash",    { 85, 40, 15, 0, 30, 1.4f, -5 }, { bronze, stick, 2, .12, 0, .6, .5 }, {}, { { 0, 3, 1 }, { 2, 0, 0, true }, { 6, 2, .9f }, { 7, 0, 0, true }, { 10, 3, 1 }, { 13, 0, 0, true } });
            add ("Scrap iron",    { 70, 50, 30, 0, 15, .9f, -0.6f },  { iron, stick, 2, .15, 0, .5, .42 },  {}, { { 0, 3, 1 }, { 3, 1, .7f }, { 6, 2, .9f }, { 8, 0, .7f }, { 10, 4, 1 }, { 14, 1, .8f } });
            add ("Slow gong",     { 30, 35, 15, 0, 30, 2.4f, 5.3f },  { bronze, felt, 1, .3, -7, .55, .62 }, {}, { { 0, 4, 1 }, { 8, 2, .6f } });
            // made for the plugin
            add ("Marching palms", { 30, 45, 30, 0, 40, 1.2f, 2.5f },    { palms, fist, 4, -.45, -3, .3, .4 }, {}, { { 0, 3, .8f }, { 4, 2, 1 }, { 8, 3, .8f }, { 12, 1, 1 } });
            add ("Rolling hides", { 30, 40, 25, 0, 30, 1.5f, -1.9f },     { hide, felt, 9, -.62, -2, .35, .62 }, { { 0, { hide, felt, 1, .3, -2, .35, .62 } } }, { { 0, 4, 1 }, { 6, 0, .7f }, { 8, 2, .9f }, { 14, 0, .8f } });
            add ("Scavenger kit", { 45, 45, 30, 0, 15, .8f, -4.2f },      { hide, fist, 1, .3, 0, .4, .4 },     { { 0, { iron, blade, 1, .3, 7, .2, .15 } }, { 1, { palms, fist, 4, .22, 0, .3, .3 } }, { 2, { oak, stick, 1, .3, 3, .1, .5 } }, { 4, { shell, fist, 2, -.2, -3, .5, .6 } } }, { { 0, 4, 1 }, { 2, 0, .7f }, { 4, 1, 1 }, { 6, 0, .5f }, { 7, 2, .7f }, { 8, 3, .9f }, { 10, 0, .8f }, { 11, 2, .6f }, { 12, 1, 1 }, { 14, 0, .6f }, { 15, 3, .8f } });
            add ("Gated temple",  { 60, 50, 25, 46, 85, 3, -9.9f, 90 },   { bronze, felt, 3, .25, -3, .7, .6 }, { { 3, { hide, fist, 2, .08, -5, .5, .7 } }, { 4, { hide, fist, 2, .08, -7, .5, .7 } } }, { { 0, 4, 1 }, { 4, 1, .9f }, { 8, 3, .9f }, { 10, 4, .8f }, { 12, 2, 1 } });
            add ("Gold splash",   { 95, 45, 15, 62, 20, .8f, -5.7f },     { bronze, blade, 4, .3, 5, .35, .3 }, {}, { { 0, 0, 1 }, { 3, 1, .6f }, { 6, 0, .8f }, { 10, 2, .9f }, { 13, 1, .7f } });
            add ("Iron bells",    { 15, 40, 10, 0, 30, 1.8f, 6.3f },     { iron, felt, 1, .3, 0, .1, .75 },    {}, { { 0, 4, 1 }, { 3, 2, .7f }, { 6, 1, .8f }, { 8, 3, .9f }, { 11, 0, .7f }, { 14, 2, .8f } });
            add ("Tortoise step", { 25, 50, 40, 66, 60, 1.2f, -8.2f },    { shell, fist, 3, .1, -4, .7, .8 },   {}, { { 0, 4, 1 }, { 3, 4, .7f }, { 6, 3, .9f }, { 8, 2, .8f }, { 10, 4, 1 }, { 13, 1, .8f }, { 14, 0, .7f } });
            add ("Kindling",      { 75, 40, 10, 0, 18, .5f, 0.8f },      { oak, stick, 2, .1, 9, 0, .22 },     { { 3, { oak, blade, 5, -.3, 4, 0, .2 } }, { 4, { oak, blade, 8, -.36, 0, 0, .2 } } }, { { 0, 1, 1 }, { 2, 0, .5f }, { 3, 0, .7f }, { 5, 2, .8f }, { 6, 1, .6f }, { 8, 3, .9f }, { 11, 0, .7f }, { 12, 1, 1 }, { 14, 4, .8f } });
            // swells (0.2.0)
            add ("Rising bronze", { 85, 40, 10, 0, 25, 1.6f, -1.2f, 80, 1, 1.9f, 18 },  { bronze, felt, 1, .3, 0, .7, .65 },  {}, { { 0, 3, 1 }, { 14, 0, 0, true } });
            add ("Applause",      { 30, 40, 15, 0, 45, 1.4f, 0.7f, 100, 2, 1.5f, 34 }, { palms, palm, 3, .4, 0, .3, .4 },    {}, { { 0, 1, .9f }, { 4, 3, .8f }, { 8, 2, 1 }, { 12, 0, .7f } });
            add ("Siege roll",    { 30, 40, 25, 0, 30, 1.5f, -5.0f, 70, 1, 1.6f, 20 },  { hide, felt, 1, .3, -3, .3, .55 },   {}, { { 0, 4, 1 }, { 12, 3, 1 }, { 15, 0, 0, true } });
            add ("Dying gong",    { 45, 35, 15, 0, 40, 2.6f, 0.7f, 70, 3, 2.1f, 9 },   { bronze, felt, 1, .3, -9, .6, .7 },  {}, { { 0, 4, 1 } });
            add ("Iron rain",     { 70, 55, 20, 0, 35, 1.6f, -0.1f, 100, 2, 2, 28 },    { iron, blade, 1, .3, 4, .35, .35 },  {}, { { 0, 0, .7f }, { 4, 2, .8f }, { 8, 1, .7f }, { 12, 4, 1 } });
            add ("Oak stampede",  { 50, 40, 25, 0, 20, .8f, 0.3f, 80, 1, 1, 26 },      { oak, stick, 1, .3, -4, .2, .4 },    { { 4, { hide, fist, 1, .3, -5, .4, .55 } } }, { { 0, 2, 1 }, { 7, 4, 1 }, { 8, 3, 1 }, { 15, 4, 1 } });
            return a;
        }();
        return v;
    }
    constexpr int kNumPresets = 30;
    // a shield's settings in the window's units
    inline float valueOf (const One& o, int what)
    {
        const double v[kNumOne] = { (double) o.wall, (double) o.by, (double) o.hands, 100.0 * o.spread, o.tune, 100.0 * o.bend, 100.0 * o.ring }; return (float) (std::round (v[what] * 100.0) / 100.0);
    }
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> v = []
        {
            std::vector<sk::Preset> a;
            for (const auto& m : made())
            {
                sk::Preset p { m.name, {} };
                if (! a.empty())
                {
                    for (int i = 0; i < kShields; ++i) for (int w = 0; w < kNumOne; ++w) p.values.push_back ({ at (i, w), valueOf (m.one[i], w) });
                    const auto& q = m.all; for (const auto& s : { std::pair<int, float> { pSpot, q.spot }, { pSmooth, q.smooth }, { pDrive, q.drive }, { pShut, q.shut }, { pYard, q.yard }, { pYardTime, q.yardT }, { pVolume, q.volume }, { pWidth, q.width }, { pSwell, q.swell }, { pSwellTime, q.over }, { pSwellSpeed, q.speed } }) p.values.push_back (s);
                }
                a.push_back (std::move (p));
            }
            return a;
        }();
        return v;
    }
    inline const Made& presetMade (int i) { return made()[(size_t) std::clamp (i, 0, kNumPresets - 1)]; }
    // the shield a preset is about: the one its pattern strikes first, or its clap
    inline int presetShield (int i) { for (const auto& s : presetMade (i).steps) if (s.strength > 0) return i == 0 ? 0 : s.shield; return 2; }

    // ---------- the steps: a row is a shield, a mark is the roof falling ----------
    constexpr int kFirstKey = 36;
    inline void preparePattern (sk::steps::Pattern& p) { p.tuned = true; p.voices = kShields; p.markAlone = true; p.note.store (kFirstKey); }
    inline void showOff (sk::steps::Pattern& p, int preset)
    {
        p.clear(); p.length.store (16); p.rate.store (3); p.swing.store (0); p.note.store (kFirstKey);
        for (const auto& s : presetMade (preset).steps)
        {
            const int c = sk::steps::Pattern::cell (s.shield, s.step); p.on[c].store (s.strength > 0 ? 1 : 0); p.mark[c].store (s.roof ? 1 : 0);
            if (s.strength > 0) p.velocity[c].store ((std::uint8_t) std::clamp ((int) std::lround (s.strength * 127.0f), 1, 127));
        }
    }

    // ---------- the keys ----------
    enum KeyKind { keyShield = 0, keyOneHand, keyRoofFalls, keyRoofHeld };
    struct Key { int kind, shield; double tune; };
    // 36 to 40 the shields, 41 the roof falls, 42 it is shut for as long as the key is down, 43 to 47 the shields struck by one hand.
    // From 48 an octave for each shield, the largest first; below 36 the largest again, deeper.
    inline Key keyOf (int note)
    {
        if (note < 36) return { keyShield, 4, std::max (-24.0, (double) (note - 36)) };
        if (note <= 40) return { keyShield, note - 36, 0.0 };
        if (note == 41) return { keyRoofFalls, 0, 0.0 };
        if (note == 42) return { keyRoofHeld, 0, 0.0 };
        if (note <= 47) return { keyOneHand, note - 43, 0.0 };
        const int o = std::min (4, (note - 48) / 12); return { keyShield, 4 - o, std::min (24.0, (double) (note - 48 - 12 * o)) };
    }

    // ---------- the window's values in the machine's own units ----------
    inline Pars toPars (const float* v)
    {
        auto pick = [v] (int i, int n) { return std::clamp ((int) std::lround (v[i]), 0, n - 1); }; Pars p;
        for (int i = 0; i < kShields; ++i)
        {
            auto& s = p.s[i]; s.wall = pick (at (i, oWall), kNumWalls); s.by = pick (at (i, oWith), kNumWith); s.hands = std::clamp ((int) std::lround (v[at (i, oHands)]), 1, 12);
            s.spread = v[at (i, oSpread)] / 100.0; s.tune = v[at (i, oTune)]; s.bend = v[at (i, oBend)] / 100.0; s.ring = v[at (i, oRing)] / 100.0;
        }
        p.spot = v[pSpot] / 100.0; p.smooth = v[pSmooth] / 100.0; p.drive = v[pDrive] / 100.0; p.yard = v[pYard] / 100.0; p.shut = v[pShut] / 100.0; p.yardT = v[pYardTime]; p.wide = v[pWidth] / 100.0; p.vary = v[pVary] / 100.0;
        return p;
    }
}
