#pragma once
// Conclave: colour tokens (0xRRGGBB). One accent, vermilion, marks the page, the layer and the dial in use, and nothing else. What is chosen inside a
// tray or switched on is `sel`, a neutral. Modulators keep their family colour. A layer's colour belongs to its slot number, never to its engine;
// no slot comes near the accent: slot 1 leans to pink and slot 6 to ochre, so the hues from red to orange are the accent's alone.
#include <cstdint>
namespace cnc { struct Theme {
    std::uint32_t bg, tabClosed, panel, panelLine, inset, line, line2, text, text2, muted, faint, accent, accentText, value, gold;      // tabClosed: trays, fields, buttons that are off
    std::uint32_t fam[8];        // played, env, lfo, random, steps, layer (use slot), macro, gesture
    std::uint32_t famText[8]; std::uint32_t slot[8], slotText[8]; std::uint32_t mute, solo, meter, input;       // input: the track's own sound in Conclave FX, the ninth of the slots
    std::uint32_t sel, trace, cap, capLow, warn, key, card; };       // sel: the chosen segment, a switch that is on. trace: a second curve or a play position in a display. cap: the dials, from the light to the foot. warn: something is wrong. key: a raised button. card: a layer that is not open
inline const Theme kDark { 0x0c0d0e,0x0f1113,0x1a1c1f,0x24272b,0x050607,0x2a2d32,0x3d4147,0xf1eee6,0xbfbcb3,0xa8a59b,0x5c5e63,0xf0522d,0xff7350,0xf1eee6,0x8a7a58,
    { 0x7f9fe0,0xeca24c,0x4cc4c8,0xe0709f,0x8ccf62,0xf1eee6,0xf1eee6,0xd4d45c }, { 0x7f9fe0,0xeca24c,0x4cc4c8,0xe0709f,0x8ccf62,0xf1eee6,0xf1eee6,0xd4d45c },
    { 0xf0a9c4,0x5e8ab8,0xb7ac6c,0xb98be0,0x8ad6bc,0xb08a4e,0xaec2fc,0x62ab85 }, { 0xf0a9c4,0x5e8ab8,0xb7ac6c,0xb98be0,0x8ad6bc,0xb08a4e,0xaec2fc,0x62ab85 }, 0xf1eee6,0xe2c04e,0xf1eee6,0x5fd0f2, 0x4a4e55,0x9fb0c4,0x474c53,0x1f2225,0xf08a9a, 0x26292d,0x1a1c1f };
inline const Theme kLight { 0xe4e1d5,0xdad7ca,0xf1eee4,0xccc8b8,0x121416,0xc6c2b2,0xa9a493,0x17181a,0x3c3b36,0x4e4b42,0x9a9686,0xa8321a,0xa8321a,0x17181a,0x9c8a5c,
    { 0x43609c,0x8b5503,0x016a6d,0xa33969,0x376c01,0x17181a,0x17181a,0x545600 }, { 0x43609c,0x8b5503,0x016a6d,0xa33969,0x376c01,0x17181a,0x17181a,0x5c5e00 },
    { 0x943a63,0x355f8a,0x6c6120,0x74489e,0x186751,0x75530f,0x49598c,0x266647 }, { 0x943a63,0x355f8a,0x6c6120,0x74489e,0x186751,0x75530f,0x49598c,0x266647 }, 0x17181a,0x735d09,0x17181a,0x00658c, 0x17181a,0x4a5a6c,0x41454b,0x15171a,0x9c2440, 0xeae7db,0xdfdccf };
// displays stay dark in the light theme and draw with kDark's text, slots and families on kLight.inset
}
