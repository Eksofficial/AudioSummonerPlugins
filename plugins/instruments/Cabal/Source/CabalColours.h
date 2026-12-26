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
// Dark: the Grimoire values (docs/design-system/tokens.json, docs/mockups/gremlin.html)
inline const Theme kDark { 0x120d0f,0x1f171a,0x1a1316,0x2a1f1d,0x0b0709,0x0b0809,0x3a2a26,0xe8dfcd,0xd0c4ae,0xa8977c,0x7d6e5a,0xd9622e,0xf08a52,0xf3ead8,0x8a7555,
    { 0x7f9fe0,0xeca24c,0x4cc4c8,0xe0709f,0x8ccf62,0xf1eee6,0xf1eee6,0xd4d45c }, { 0x7f9fe0,0xeca24c,0x4cc4c8,0xe0709f,0x8ccf62,0xf1eee6,0xf1eee6,0xd4d45c },
    { 0xf08fb0,0x62a0e0,0xd9b94c,0xb98be0,0x66d0b4,0xe0a04a,0x93a4f4,0x62bd7c }, { 0xf08fb0,0x62a0e0,0xd9b94c,0xb98be0,0x66d0b4,0xe0a04a,0x93a4f4,0x62bd7c }, 0xf1eee6,0xe2c04e,0xf1eee6,0x5fd0f2, 0x3a2a26,0xc9a46a,0x3a2e30,0x171113,0xf08a9a, 0x241a1d,0x17110f };
inline const Theme kLight { 0xf2ebda,0xe6dcc2,0xf8f2e3,0xc4b392,0x2a2f36,0xd6c8a6,0xbfa97f,0x2b2018,0x4a3b2a,0x66553f,0xa5936f,0xd85a22,0xa8400f,0x2b2018,0x8c7a58,
    { 0x43609c,0x8b5503,0x016a6d,0xa33969,0x376c01,0x17181a,0x17181a,0x545600 }, { 0x43609c,0x8b5503,0x016a6d,0xa33969,0x376c01,0x17181a,0x17181a,0x5c5e00 },
    { 0xb0466f,0x2f68a8,0x957619,0x7c48a8,0x17806a,0xa35f0e,0x4a5cb0,0x2a7a46 }, { 0xa0406a,0x2b5f98,0x7d6312,0x6f3f98,0x126e5a,0x8a500a,0x41519c,0x246a3c }, 0x17181a,0x735d09,0x17181a,0x00658c, 0x2e2725,0x4a5a6c,0xffffff,0xe6dcc2,0x9c2440, 0xfbf7ec,0xf8f2e3 };   // parchment: the Rite 2.0 family's light skin (docs/design-system/light-skin.md)
// The toys' own colours (docs/cabal/onescreen): one an engine, in engine order, and one an effect, in effect order. The same colour is the accent
// wherever that engine or effect has a panel of its own; a layer keeps its slot colour on the timeline, so that two of one engine stay apart.
inline constexpr std::uint32_t kEngineTint[13] = { 0x62ab85, 0x8ad6bc, 0xe2c04e, 0x5e8ab8, 0xb7ac6c, 0xb08a4e, 0xf0a9c4, 0xb98be0, 0xaec2fc, 0x5fd0f2, 0xd9622e, 0xb8cc3a, 0xb6b2d6 };
inline constexpr std::uint32_t kFxTint[10] = { 0xe8692e, 0xf08cb0, 0xd8b84a, 0x5ed8b4, 0x5ea2e8, 0xe09a3c, 0x8ea4ff, 0x5cc484, 0xb884f0, 0x8fd0f2 };
// the tabs that are not about one engine or effect: Spirits (when the layer is empty), Ties, Crypt, Forces, Rites, Grimoire, Main (ember)
inline constexpr std::uint32_t kPageTint[7] = { 0xe8682e, 0x4fb8a0, 0x8ea4ff, 0x5ea2e8, 0xb884f0, 0xd8b84a, 0xe8682e };
// Displays stay dark in both themes. In Light the dark is slate, not black: kSlate is kDark with slate grounds, lines and words.
inline Theme slateOf (Theme t) { t.bg = t.inset = 0x2a2f36; t.panel = t.tabClosed = 0x343a43; t.line = t.line2 = t.panelLine = 0x434b55; t.text = t.accentText = t.value = 0xe9eaed; t.text2 = 0xd4d6da; t.muted = 0xb9bcc2; t.faint = 0x8b919a; return t; }
inline const Theme kSlate = slateOf (kDark);
// what a display draws with: text, slots and families on Scr().inset
}
