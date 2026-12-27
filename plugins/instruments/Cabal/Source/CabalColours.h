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
// Dark: the grimoire on slate: a ground with a trace of smoke, near-slate panels, bone, ember and old gold
inline const Theme kDark { 0x1f2028,0x21252d,0x171a21,0x4a4436,0x101318,0x2a2e37,0x3a3f4a,0xe8dcbc,0xd4c8a6,0xa9a08c,0x6e6a60,0xe8683f,0xf2825a,0xe8dcbc,0xbf9f5f,
    { 0x7f9fe0,0xeca24c,0x4cc4c8,0xe0709f,0x8ccf62,0xf1eee6,0xf1eee6,0xd4d45c }, { 0x7f9fe0,0xeca24c,0x4cc4c8,0xe0709f,0x8ccf62,0xf1eee6,0xf1eee6,0xd4d45c },
    { 0xf08fb0,0x62a0e0,0xd9b94c,0xb98be0,0x66d0b4,0xe0a04a,0x93a4f4,0x62bd7c }, { 0xf08fb0,0x62a0e0,0xd9b94c,0xb98be0,0x66d0b4,0xe0a04a,0x93a4f4,0x62bd7c }, 0xf1eee6,0xe2c04e,0xf1eee6,0x5fd0f2, 0x3a2a26,0xc9a46a,0x3a2e30,0x171113,0xf08a9a, 0x21252d,0x21252d };
inline const Theme kLight { 0xeae0c8,0xefe5cc,0xf8f2e3,0xc4b392,0x1d2129,0xd6c8a6,0xbfa97f,0x2b2018,0x4a3b2a,0x66553f,0xa5936f,0xc0491a,0xa8400f,0x2b2018,0x946f2b,
    { 0x43609c,0x8b5503,0x016a6d,0xa33969,0x376c01,0x17181a,0x17181a,0x545600 }, { 0x43609c,0x8b5503,0x016a6d,0xa33969,0x376c01,0x17181a,0x17181a,0x5c5e00 },
    { 0xb0466f,0x2f68a8,0x957619,0x7c48a8,0x17806a,0xa35f0e,0x4a5cb0,0x2a7a46 }, { 0xa0406a,0x2b5f98,0x7d6312,0x6f3f98,0x126e5a,0x8a500a,0x41519c,0x246a3c }, 0x17181a,0x735d09,0x17181a,0x00658c, 0x2e2725,0x4a5a6c,0xffffff,0xe6dcc2,0x9c2440, 0xefe5cc,0xefe5cc };   // parchment, in the grimoire's frames
// The toys' own colours (docs/cabal/onescreen): one an engine, in engine order, and one an effect, in effect order. The same colour is the accent
// wherever that engine or effect has a panel of its own; a layer keeps its slot colour on the timeline, so that two of one engine stay apart.
inline constexpr std::uint32_t kEngineTint[13] = { 0x62ab85, 0x8ad6bc, 0xe2c04e, 0x5e8ab8, 0xb7ac6c, 0xb08a4e, 0xf0a9c4, 0xb98be0, 0xaec2fc, 0x5fd0f2, 0xd9622e, 0xb8cc3a, 0xb6b2d6 };
inline constexpr std::uint32_t kFxTint[10] = { 0xe8692e, 0xf08cb0, 0xd8b84a, 0x5ed8b4, 0x5ea2e8, 0xe09a3c, 0x8ea4ff, 0x5cc484, 0xb884f0, 0x8fd0f2 };
// the tabs that are not about one engine or effect: Spirits (when the layer is empty), Ties, Crypt, Forces, Rites, Grimoire, Main (ember)
inline constexpr std::uint32_t kPageTint[7] = { 0xe8682e, 0x4fb8a0, 0x8ea4ff, 0x5ea2e8, 0xb884f0, 0xd8b84a, 0xe8682e };
// Displays stay dark in both themes. In Light the dark is slate, not black: kSlate is kDark with slate grounds and lines.
inline Theme slateOf (Theme t) { t.bg = t.inset = 0x1d2129; t.panel = t.tabClosed = 0x262b35; t.line = t.line2 = t.panelLine = 0x353b47; return t; }
inline const Theme kSlate = slateOf (kDark);
// what a display draws with: text, slots and families on Scr().inset
}
