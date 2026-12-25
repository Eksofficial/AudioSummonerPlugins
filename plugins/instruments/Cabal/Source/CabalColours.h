#pragma once
// Cabal: colour tokens (0xRRGGBB), the "White Altar" look (docs/cabal/onescreen). Warm paper or warm charcoal, soft rounded panels, one accent, ember, that
// marks the page, the layer and the dial in use, and dark screens in both themes. What is chosen inside a tray or switched on is `sel`, a dark fill with an
// ember rim. Modulators keep their family colour. A layer's colour belongs to its slot number, never to its engine.
#include <cstdint>
namespace cnc { struct Theme {
    std::uint32_t bg, tabClosed, panel, panelLine, inset, line, line2, text, text2, muted, faint, accent, accentText, value, gold;      // tabClosed: trays, fields, buttons that are off
    std::uint32_t fam[8];        // played, env, lfo, random, steps, layer (use slot), macro, gesture
    std::uint32_t famText[8]; std::uint32_t slot[8], slotText[8]; std::uint32_t mute, solo, meter, input;       // input: the track's own sound in Cabal FX, the ninth of the slots
    std::uint32_t sel, trace, cap, capLow, warn, key, card; };       // sel: the chosen segment, a switch that is on. trace: a second curve or a play position in a display. cap: the dials, from the light to the foot. warn: something is wrong. key: a raised button. card: a layer that is not open
inline const Theme kDark { 0x1c1918,0x2c2826,0x2b2725,0x494240,0x0f0c0b,0x151211,0x5a514c,0xf0e9df,0xd6cdc3,0xa29689,0x6e645c,0xe8682e,0xf58a55,0xf3eee6,0xc9b891,
    { 0x7f9fe0,0xeca24c,0x4cc4c8,0xe0709f,0x8ccf62,0xf1eee6,0xf1eee6,0xd4d45c }, { 0x7f9fe0,0xeca24c,0x4cc4c8,0xe0709f,0x8ccf62,0xf1eee6,0xf1eee6,0xd4d45c },
    { 0xf08fb0,0x62a0e0,0xd9b94c,0xb98be0,0x66d0b4,0xe0a04a,0x93a4f4,0x62bd7c }, { 0xf08fb0,0x62a0e0,0xd9b94c,0xb98be0,0x66d0b4,0xe0a04a,0x93a4f4,0x62bd7c }, 0xf1eee6,0xe2c04e,0xf1eee6,0x5fd0f2, 0x352f2c,0x9fb0c4,0x4d4643,0x2a2523,0xf08a9a, 0x3a3432,0x262220 };
inline const Theme kLight { 0xebe8e3,0xdfdbd4,0xf5f3ef,0xd3cdc3,0x17120f,0xd2ccc3,0xb4aca0,0x262120,0x453d39,0x7c716a,0xa89f95,0xd85a22,0xb2451a,0x2a2422,0x8c7a58,
    { 0x43609c,0x8b5503,0x016a6d,0xa33969,0x376c01,0x17181a,0x17181a,0x545600 }, { 0x43609c,0x8b5503,0x016a6d,0xa33969,0x376c01,0x17181a,0x17181a,0x5c5e00 },
    { 0xb0466f,0x2f68a8,0x957619,0x7c48a8,0x17806a,0xa35f0e,0x4a5cb0,0x2a7a46 }, { 0xa0406a,0x2b5f98,0x7d6312,0x6f3f98,0x126e5a,0x8a500a,0x41519c,0x246a3c }, 0x17181a,0x735d09,0x17181a,0x00658c, 0x2e2725,0x4a5a6c,0xffffff,0xe6e1d8,0x9c2440, 0xfbfaf7,0xf5f3ef };
// displays stay dark in both themes and draw with kDark's text, slots and families on T().inset
}
